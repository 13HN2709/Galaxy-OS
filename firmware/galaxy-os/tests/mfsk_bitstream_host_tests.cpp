#include "../src/digital/mfsk/MfskBitstream.h"
#include "../src/digital/mfsk/MfskToneBank.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <array>
#include <limits>
#include <cmath>
using namespace mfsk;
using Quad=std::array<SoftBit,4>;
static uint32_t rng=0x5ca1ab1e;
static uint32_t random32() { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
// Independent forward fixture: explicit delay lines with 10 cascaded
// diagonals, not the receiver's collapsed-delay implementation.
struct TxInterleaveFixture {
  uint8_t data[10][4][4]{};
  unsigned word(unsigned v) {
    for(auto& layer:data) {
      unsigned result=0;
      for(unsigned lane=0;lane<4;++lane) {
        for(unsigned j=0;j<3;++j) layer[lane][j]=layer[lane][j+1];
        layer[lane][3]=(v>>(3-lane))&1u;
        result=result*2+layer[lane][3-lane];
      }
      v=result;
    }
    return v;
  }
};
struct EncoderFixture {
  bool history[7]{};
  std::array<unsigned,2> pair(bool bit) {
    for(unsigned i=6;i>0;--i) history[i]=history[i-1];
    history[0]=bit;
    return {unsigned(history[0]^history[2]^history[3]^history[5]^history[6]),
            unsigned(history[0]^history[1]^history[2]^history[3]^history[6])};
  }
};
static std::vector<bool> sequence(unsigned n) {
  std::vector<bool> v(n);
  for(unsigned i=0;i<n;++i) v[i]=(i<64)?false:((random32()&1u)!=0);
  return v;
}
static void checkDelay() {
  Deinterleaver rx; TxInterleaveFixture tx;
  unsigned input[512]{};
  for(unsigned i=0;i<512;++i) {
    input[i]=random32()&15u;
    unsigned w=tx.word(input[i]); SoftBit q[4]{},o[4]{};
    for(unsigned k=0;k<4;++k) q[k]=(w&(8u>>k))?127:-127;
    bool ok=rx.push(q,o);
    assert(ok==(i>=30));
    if(ok) for(unsigned k=0;k<4;++k) assert((o[k]>0)==bool(input[i-30]&(8u>>k)));
  }
  rx.reset(); SoftBit q[4]{127,127,127,127},o[4]{};
  assert(!rx.push(q,o)); assert(o[0]==0&&o[1]==0&&o[2]==0&&o[3]==127);
}
static void checkFec() {
  Viterbi v; EncoderFixture enc;
  auto bits=sequence(4096);
  unsigned out=0;
  for(unsigned i=0;i<bits.size();++i) {
    auto c=enc.pair(bits[i]);
    SoftBit a=c[0]?113:-113,b=c[1]?99:-99;
    if(i>100&&i%23==0) a=-a;
    if(i>100&&i%71==0) b=0;
    auto r=v.push(a,b);
    assert(r.ready==(i>=47));
    if(r.ready) assert(r.bit==bits[out++]);
  }
  assert(out==bits.size()-47);
  v.reset();
  for(unsigned i=0;i<47;++i) assert(!v.push(0,0).ready);
  assert(v.push(0,0).ready); // no validity/lock claim
  v.reset();
  // Long extreme sequence: finite, normalized path metrics under stress.
  for(unsigned i=0;i<100000;++i) (void)v.push(-128,127);
}
static void checkPipeline(Mode mode,uint32_t rate,bool fades) {
  auto bits=sequence(1024);
  // 30-symbol interleaver latency, 47-bit FEC latency; append sufficient
  // zero padding to decode the entire original fixture.
  const unsigned original=bits.size();
  bits.resize(original+160,false);
  EncoderFixture enc; TxInterleaveFixture tx; ToneBank bank;
  Bitstream rx;
  assert(bank.configure(mode,1500.0f,rate));
  static constexpr unsigned toneLabel[16]={0,1,3,2,6,7,5,4,12,13,15,14,10,11,9,8};
  std::vector<int16_t> audio(bank.symbolSamples());
  unsigned out=0, sym=0;
  double phase=0.1;
  for(unsigned i=0;i<bits.size();i+=2,++sym) {
    auto a=enc.pair(bits[i]),b=enc.pair(bits[i+1]);
    unsigned w=tx.word(a[0]*8+a[1]*4+b[0]*2+b[1]);
    double f=1500.0+(double(toneLabel[w])-7.5)*double(toneSpacing(mode));
    for(auto& sample:audio) {
      phase+=6.283185307179586*f/double(rate);
      if(phase>6.283185307179586) phase-=6.283185307179586;
      const int noise=int(random32()%801)-400;
      sample=int16_t(std::lround(6200.0*std::sin(phase)+noise+321.0));
    }
    auto m=bank.analyse(audio.data(),audio.size()); SoftBit q[4]{};
    // Known erasure injection (independent of receiver lock detection).
    if(!(fades&&sym>=140&&sym<144)) {
      assert(m.valid&&m.grayWord==w);
      for(unsigned k=0;k<4;++k) q[k]=quantizeSoft(m.soft[k]);
    }
    bool outBits[2]{};
    const auto n=rx.push(q,outBits);
    for(unsigned k=0;k<n;++k) {
      if(out<original) assert(bits[out]==outBits[k]);
      ++out;
    }
  }
  assert(out>=original);
  rx.reset(); SoftBit q[4]{}; bool o[2]{};
  for(unsigned i=0;i<53;++i) assert(rx.push(q,o)==0);
}
int main() {
  assert(quantizeSoft(1.0f)==127&&quantizeSoft(-1.0f)==-127);
  assert(quantizeSoft(0.0f)==0&&quantizeSoft(std::numeric_limits<float>::quiet_NaN())==0);
  checkDelay(); checkFec();
  for(bool fades:{false,true}) {
    checkPipeline(Mode::Mfsk16,4000,fades);
    checkPipeline(Mode::Mfsk32,4000,fades);
    checkPipeline(Mode::Mfsk64,6000,fades);
  }
  std::printf("MFSK soft-bit chain: 482 delay symbols, 4049 noisy FEC bits, 6 x 1024 audio-to-bit fixtures (3 modes, clean/4 symbol erasure); bitstream=%zu B\n",sizeof(Bitstream));
}
