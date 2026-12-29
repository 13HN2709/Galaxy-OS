#include "../src/digital/mfsk/MfskBitstream.h"
#include "../src/digital/mfsk/MfskToneBank.h"
#include "../src/digital/mfsk/MfskVaricode.h"
#include "../src/digital/mfsk/MfskSymbolTiming.h"
#include "../src/digital/mfsk/MfskCenterSearch.h"
#include <algorithm>
#include <cassert>
#include <string>
#include <cstdio>
#include <vector>
#include <array>
#include <limits>
#include <cmath>
#include "MfskFldigiReferenceFixture.h"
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
  static constexpr unsigned toneLabel[16]={0,1,3,2,7,6,4,5,15,14,12,13,8,9,11,10};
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

// Independent published bit-string fixtures, compared against the
// numerical assignments above and against Fldigi at its pinned revision.
static constexpr const char* wireWords[256] = {
  "11101011100", "11101100000", "11101101000", "11101101100", "11101110000", "11101110100", "11101111000", "11101111100", "10101000", "11110000000", "11110100000", "11110101000", "11110101100", "10101100", "11110110000", "11110110100",
  "11110111000", "11110111100", "11111000000", "11111010000", "11111010100", "11111011000", "11111011100", "11111100000", "11111101000", "11111101100", "11111110000", "11111110100", "11111111000", "11111111100", "100000000000", "101000000000",
  "100", "111000000", "111111100", "1011011000", "1010101000", "1010100000", "1000000000", "110111100", "111110100", "111110000", "1010110100", "111100000", "10100000", "111011000", "111010100", "111101000",
  "11100000", "11110000", "101000000", "101010100", "101110100", "101100000", "101101100", "110100000", "110000000", "110101100", "111101100", "111111000", "1011000000", "111011100", "1010111100", "111010000",
  "1010000000", "10111100", "100000000", "11010100", "11011100", "10111000", "11111000", "101010000", "101011000", "11000000", "110110100", "101111100", "11110100", "11101000", "11111100", "11010000",
  "11101100", "110110000", "11011000", "10110100", "10110000", "101011100", "110101000", "101101000", "101110000", "101111000", "110111000", "1011101000", "1011010000", "1011101100", "1011010100", "1010110000",
  "1010101100", "10100", "1100000", "111000", "110100", "1000", "1010000", "1011000", "110000", "11000", "10000000", "1110000", "101100", "1000000", "11100", "10000",
  "1010100", "1111000", "100000", "101000", "1100", "111100", "1101100", "1101000", "1110100", "1011100", "1111100", "1011011100", "1010111000", "1011100000", "1011110000", "101010000000",
  "101010100000", "101010101000", "101010101100", "101010110000", "101010110100", "101010111000", "101010111100", "101011000000", "101011010000", "101011010100", "101011011000", "101011011100", "101011100000", "101011101000", "101011101100", "101011110000",
  "101011110100", "101011111000", "101011111100", "101100000000", "101101000000", "101101010000", "101101010100", "101101011000", "101101011100", "101101100000", "101101101000", "101101101100", "101101110000", "101101110100", "101101111000", "101101111100",
  "1011110100", "1011111000", "1011111100", "1100000000", "1101000000", "1101010000", "1101010100", "1101011000", "1101011100", "1101100000", "1101101000", "1101101100", "1101110000", "1101110100", "1101111000", "1101111100",
  "1110000000", "1110100000", "1110101000", "1110101100", "1110110000", "1110110100", "1110111000", "1110111100", "1111000000", "1111010000", "1111010100", "1111011000", "1111011100", "1111100000", "1111101000", "1111101100",
  "1111110000", "1111110100", "1111111000", "1111111100", "10000000000", "10100000000", "10101000000", "10101010000", "10101010100", "10101011000", "10101011100", "10101100000", "10101101000", "10101101100", "10101110000", "10101110100",
  "10101111000", "10101111100", "10110000000", "10110100000", "10110101000", "10110101100", "10110110000", "10110110100", "10110111000", "10110111100", "10111000000", "10111010000", "10111010100", "10111011000", "10111011100", "10111100000",
  "10111101000", "10111101100", "10111110000", "10111110100", "10111111000", "10111111100", "11000000000", "11010000000", "11010100000", "11010101000", "11010101100", "11010110000", "11010110100", "11010111000", "11010111100", "11011000000",
  "11011010000", "11011010100", "11011011000", "11011011100", "11011100000", "11011101000", "11011101100", "11011110000", "11011110100", "11011111000", "11011111100", "11100000000", "11101000000", "11101010000", "11101010100", "11101011000",
};
static void appendWord(std::vector<bool>& bits, unsigned octet) {
  for(const char* p=wireWords[octet];*p;++p) bits.push_back(*p=='1');
}
static bool isOctet(VaricodeEvent e) {
  return e.kind==VaricodeKind::TextOctet || e.kind==VaricodeKind::Control;
}
static void checkVaricode() {
  VaricodeRx rx;
  std::vector<bool> bits(32,false);
  for(unsigned i=0;i<256;++i) appendWord(bits,i);
  bits.push_back(true); // next initial 1 flushes previous word
  unsigned n=0;
  for(bool b:bits) {
    auto e=rx.push(b);
    if(isOctet(e)) {
      assert(n<256 && e.byte==n);
      bool printable=(n>=32&&n<=126)||n>=160;
      assert((e.kind==VaricodeKind::TextOctet)==printable);
      ++n;
    } else assert(e.kind==VaricodeKind::None);
  }
  assert(n==256);

  rx.reset();
  // Exhaust all possible bounded, structurally valid words. Independent
  // recognition by bit-string equality, not the decoder's integer table.
  unsigned rejected=0, accepted=0;
  for(unsigned len=3;len<=12;++len) {
    for(unsigned w=1u<<(len-1);w<(1u<<len);++w) {
      if((w&3u)!=0) continue;
      std::string s;
      for(unsigned j=len;j>0;--j) s+=((w>>(j-1))&1u)?'1':'0';
      bool internal=false;
      for(unsigned j=0;j+2<s.size();++j)
        if(s[j]=='0'&&s[j+1]=='0'&&s[j+2]=='1') internal=true;
      if(internal) continue;
      int expected=-1;
      for(unsigned i=0;i<256;++i) if(s==wireWords[i]) expected=int(i);
      rx.reset();
      assert(rx.push(false).kind==VaricodeKind::None);
      assert(rx.push(false).kind==VaricodeKind::None);
      for(char c:s) assert(rx.push(c=='1').kind==VaricodeKind::None);
      auto e=rx.push(true);
      if(expected<0) { assert(e.kind==VaricodeKind::Discarded); ++rejected; }
      else { assert(isOctet(e)&&e.byte==expected); ++accepted; }
    }
  }
  assert(accepted==256 && rejected>0);

  rx.reset();
  for(unsigned i=0;i<100000;++i) assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(true).kind==VaricodeKind::None);
  for(unsigned i=0;i<100000;++i) assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(true).kind==VaricodeKind::Discarded);
  // New start already seen. "1100" is t.
  assert(rx.push(true).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  auto e=rx.push(true); assert(e.kind==VaricodeKind::TextOctet&&e.byte=='t');
  rx.reset();
  // A partial word without a boundary must not be emitted.
  assert(rx.push(true).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(true).kind==VaricodeKind::None);
  for(unsigned i=0;i<100000;++i) assert(rx.push(true).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(false).kind==VaricodeKind::None);
  assert(rx.push(true).kind==VaricodeKind::Discarded);
  std::printf("MFSK Varicode: %u assigned and %u unassigned bounded words; idle/reset/resync verified; parser=%zu B\n",
              accepted,rejected,sizeof(VaricodeRx));
}
static void checkTextPipeline(Mode mode,uint32_t rate,bool fades) {
  // Synthetic independent public-protocol message; no external recording.
  const std::string msg="CQ CQ DE TEST\r\nHello Galaxy OS! MFSK 16/32/64; 1234567890.\r\n";
  std::vector<uint8_t> expected(msg.begin(),msg.end());
  expected.insert(expected.end(),{0,0xe4,0xf6,0xfc,0xdf,10,0});
  std::vector<bool> bits(64,false);
  for(auto c:expected) appendWord(bits,c);
  bits.push_back(true);
  bits.resize(bits.size()+160+(bits.size()&1u),false);
  EncoderFixture enc; TxInterleaveFixture tx;
  ToneBank bank; Bitstream fec; VaricodeRx text;
  assert(bank.configure(mode,1500.0f,rate));
  static constexpr unsigned toneLabel[16]={0,1,3,2,7,6,4,5,15,14,12,13,8,9,11,10};
  std::vector<int16_t> audio(bank.symbolSamples());
  std::vector<uint8_t> actual;
  double phase=0.1;
  for(unsigned i=0;i<bits.size();i+=2) {
    auto a=enc.pair(bits[i]),b=enc.pair(bits[i+1]);
    unsigned w=tx.word(a[0]*8+a[1]*4+b[0]*2+b[1]);
    double f=1500.0+(double(toneLabel[w])-7.5)*double(toneSpacing(mode));
    for(auto& sample:audio) {
      phase+=6.283185307179586*f/double(rate);
      if(phase>6.283185307179586) phase-=6.283185307179586;
      sample=int16_t(std::lround(6200.0*std::sin(phase)+int(random32()%801)-400+321.0));
    }
    auto m=bank.analyse(audio.data(),audio.size()); SoftBit q[4]{};
    if(!(fades&&i/2>=140&&i/2<144)) {
      assert(m.valid&&m.grayWord==w);
      for(unsigned k=0;k<4;++k) q[k]=quantizeSoft(m.soft[k]);
    }
    bool outBits[2]{};
    const auto n=fec.push(q,outBits);
    for(unsigned k=0;k<n;++k) {
      auto event=text.push(outBits[k]);
      if(isOctet(event)) actual.push_back(event.byte);
      else assert(event.kind==VaricodeKind::None);
    }
  }
  assert(actual==expected);
  std::printf("MFSK %.3f baud fixture: %zu exact octets (%s)\n",double(toneSpacing(mode)),actual.size(),fades?"4 erased symbols":"clean");
}


static void checkAcquiredText(Mode mode,uint32_t rate,double shift,bool unknownCenter=false,bool tracking=false) {
  // Start receiving mid-way through an independently encoded, continuous
  // signal. Random prefix allows acquisition and decoder convergence.
  // The actual message follows a long zero separator. Only the exact
  // known suffix is checked: upstream lock/integrity remains a separate gate.
  std::vector<bool> bits(unknownCenter?640:320);
  for(unsigned i=0;i<bits.size();++i) bits[i]=(random32()&1u)!=0;
  bits.resize(bits.size()+64,false);
  const std::string message="CQ TEST: Galaxy OS MFSK. HELLO ROCKY! 73\r\n";
  const std::vector<uint8_t> expected(message.begin(),message.end());
  for(auto c:expected) appendWord(bits,c);
  bits.push_back(true);
  bits.resize(bits.size()+160+(bits.size()&1u),false);
  EncoderFixture enc;
  TxInterleaveFixture tx;
  SymbolTiming timing;
  Bitstream fec;
  VaricodeRx parser;
  CenterSearch search;
  bool centerFound=!unknownCenter;
  if(unknownCenter) assert(search.configure(mode,1500.0f,rate));
  else assert(timing.configure(mode,1500.0f,rate,tracking));
  const auto samples=samplesPerSymbol(mode,rate);
  const unsigned skip=unsigned(5*samples+samples/3+1);
  static constexpr unsigned toneLabel[16]={0,1,3,2,7,6,4,5,15,14,12,13,8,9,11,10};
  std::vector<uint8_t> actual;
  double phase=0.1;
  unsigned index=0,locks=0,losses=0;
  for(unsigned i=0;i<bits.size();i+=2) {
    auto a=enc.pair(bits[i]),b=enc.pair(bits[i+1]);
    unsigned w=tx.word(a[0]*8+a[1]*4+b[0]*2+b[1]);
    const double wander=tracking&&i/2>128?std::min(1.35,double(i/2-128)*0.0045)*(shift<0?-1.0:1.0):0.0;
    double freq=1500.0+(double(toneLabel[w])-7.5+shift+wander)*double(toneSpacing(mode));
    for(unsigned j=0;j<samples;++j,++index) {
      phase+=6.283185307179586*freq/double(rate);
      if(phase>6.283185307179586) phase-=6.283185307179586;
      const auto x=int16_t(std::lround(6200.0*std::sin(phase)+int(random32()%801)-400+321.0));
      if(index<skip) continue;
      if(!centerFound) {
        float center=0;
        if(search.push(x,center)) {
          assert(std::fabs(center-(1500.0f+float(shift)*toneSpacing(mode)))<=0.08f*toneSpacing(mode));
          assert(index<skip+100*samples);
          assert(timing.configure(mode,center,rate,tracking));
          centerFound=true;
        }
        continue;
      }
      SymbolMetrics m;
      const auto event=timing.push(x,m);
      if(event==TimingEvent::Acquired) { ++locks; fec.reset(); parser.reset(); }
      else if(event==TimingEvent::Lost) { ++losses; fec.reset(); parser.reset(); }
      else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure) {
        SoftBit q[4]{};
        if(event==TimingEvent::Symbol)
          for(unsigned k=0;k<4;++k) q[k]=quantizeSoft(m.soft[k]);
        bool outBits[2]{};
        const auto n=fec.push(q,outBits);
        for(unsigned k=0;k<n;++k) {
          auto ch=parser.push(outBits[k]);
          if(isOctet(ch)) actual.push_back(ch.byte);
        }
      }
    }
  }
  assert(centerFound && locks==1 && losses==0);
  assert(actual.size()>=expected.size());
  assert(std::equal(expected.begin(),expected.end(),actual.end()-expected.size()));
  std::printf("MFSK acquired %.3f baud: %zu exact suffix octets, fractional midstream start, offset %.2f tones (%s center%s)\n",double(toneSpacing(mode)),expected.size(),shift,unknownCenter?"automatic":"configured",tracking?", tracking":"");
}


// Unlike the earlier self-consistent synthetic encoder fixtures, these tone
// traces come from PCM rendered by pinned upstream modem components; neither
// TX Gray mapping nor FEC is computed by this test. Audio is rendered locally
// from the independent measured indices, without a network dependency.
static void checkFldigiReference(Mode mode,uint32_t rate,float shift,int clockPpm=0) {
  const char* trace=mode==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
  CenterSearch search; SymbolTiming timing; Bitstream fec; VaricodeRx parser;
  assert(search.configure(mode,1500.0f,rate));
  bool centerFound=false;
  unsigned locks=0,losses=0,erasures=0;
  std::string text;
  const auto n=samplesPerSymbol(mode,rate);
  double phase=0.37;
  float center=0;
  const double ratio=1.0+double(clockPpm)/1e6;
  const double actualCenter=(1500.0+shift*toneSpacing(mode))/ratio;
  size_t previousEnd=0;
  for(unsigned sym=0;trace[sym];++sym) {
    const char digit=trace[sym];
    const unsigned tone=digit<='9'?digit-'0':digit-'a'+10;
    assert(tone<16);
    const double frequency=actualCenter+(double(tone)-7.5)*toneSpacing(mode)/ratio;
    const size_t end=std::lround((sym+1)*n*ratio);
    const size_t length=end-previousEnd;previousEnd=end;
    for(size_t j=0;j<length;++j) {
      phase+=6.283185307179586*frequency/rate;
      if(phase>=6.283185307179586)phase-=6.283185307179586;
      const int16_t sample=int16_t(std::lround(12000.0*std::cos(phase)+int(random32()%401)-200));
      if(!centerFound) {
        if(search.push(sample,center)) {
          assert(std::fabs(center-actualCenter)<0.1*toneSpacing(mode));
          centerFound=true;assert(timing.configure(mode,center,rate,true,clockPpm!=0));
        }
        continue;
      }
      SymbolMetrics met;
      const auto event=timing.push(sample,met);
      if(event==TimingEvent::Acquired){++locks;fec.reset();parser.reset();}
      else if(event==TimingEvent::Lost){++losses;fec.reset();parser.reset();centerFound=false;search.reset();}
      else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure) {
        SoftBit q[4]{};
        if(event==TimingEvent::Symbol)for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(met.soft[k]);
        else ++erasures;
        bool bits[2]{};
        const auto count=fec.push(q,bits);
        for(unsigned k=0;k<count;++k){const auto e=parser.push(bits[k]);if(isOctet(e))text+=char(e.byte);}
      }
    }
  }
  // Carrier-only zero flush can trigger Lost after the complete message.
  const std::string expected=mfsk_reference::kExpectedTail;
  const auto pos=text.find(expected);
  assert(locks==1&&losses<=1&&erasures==0&&pos!=std::string::npos);
  assert(text.size()-pos-expected.size()<=3); // only CR/EOT/CR after payload
  for(size_t i=pos+expected.size();i<text.size();++i)assert(text[i]=='\r'||text[i]=='\x04');
  if(clockPpm) std::printf("Fldigi independent clock trace: %.3f baud, %+d ppm, %zu exact tail octets\n",double(toneSpacing(mode)),clockPpm,expected.size());
  else std::printf("Fldigi independently measured tone trace: %.3f baud, %+0.2f tones, %zu exact tail octets\n",
                  double(toneSpacing(mode)),double(shift),expected.size());
}

int main() {
  assert(quantizeSoft(1.0f)==127&&quantizeSoft(-1.0f)==-127);
  assert(quantizeSoft(0.0f)==0&&quantizeSoft(std::numeric_limits<float>::quiet_NaN())==0);
  checkDelay(); checkFec(); checkVaricode();
  for(bool fades:{false,true}) {
    checkPipeline(Mode::Mfsk16,4000,fades);
    checkPipeline(Mode::Mfsk32,4000,fades);
    checkPipeline(Mode::Mfsk64,6000,fades);
    checkTextPipeline(Mode::Mfsk16,4000,fades);
    checkTextPipeline(Mode::Mfsk32,4000,fades);
    checkTextPipeline(Mode::Mfsk64,6000,fades);
  }
  for(double shift:{-0.1,0.1}) {
    checkAcquiredText(Mode::Mfsk16,4000,shift);
    checkAcquiredText(Mode::Mfsk32,4000,shift);
    checkAcquiredText(Mode::Mfsk64,6000,shift);
  }
  for(double shift:{-2.37,2.63}) {
    checkAcquiredText(Mode::Mfsk16,4000,shift,true);
    checkAcquiredText(Mode::Mfsk32,4000,shift,true);
    checkAcquiredText(Mode::Mfsk64,6000,shift,true);
  }
  for(double shift:{-2.37,2.63}) {
    checkAcquiredText(Mode::Mfsk16,4000,shift,true,true);
    checkAcquiredText(Mode::Mfsk32,4000,shift,true,true);
    checkAcquiredText(Mode::Mfsk64,6000,shift,true,true);
  }
  for(float shift:{0.0f,-1.37f,1.63f}) {
    checkFldigiReference(Mode::Mfsk16,4000,shift);
    checkFldigiReference(Mode::Mfsk32,4000,shift);
    checkFldigiReference(Mode::Mfsk64,6000,shift);
  }
  for(int ppm:{-4000,4000}) {
    checkFldigiReference(Mode::Mfsk16,4000,0.0f,ppm);
    checkFldigiReference(Mode::Mfsk32,4000,0.0f,ppm);
    checkFldigiReference(Mode::Mfsk64,6000,0.0f,ppm);
  }
  std::printf("MFSK soft-bit chain: 482 delay symbols, 4049 noisy FEC bits, 6 x 1024 audio-to-bit fixtures (3 modes, clean/4 symbol erasure); bitstream=%zu B\n",sizeof(Bitstream));
}
