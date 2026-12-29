#include "../src/digital/mfsk/MfskBitstream.h"
#include "../src/digital/mfsk/MfskQualityGate.h"
#include "../src/digital/mfsk/MfskTextSession.h"
#include "../src/digital/mfsk/MfskPcmQueue.h"
#include "../src/digital/mfsk/MfskRxRuntime.h"
#include "../src/digital/mfsk/MfskCaptureGrid.h"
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
static void checkFldigiReference(Mode mode,uint32_t rate,float shift,int clockPpm=0,bool noisy=false) {
  const char* trace=mode==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
  CenterSearch search; SymbolTiming timing; Bitstream fec; VaricodeRx parser;
  QualifiedBitstream qualified; VaricodeRx qualifiedParser; std::string gated;
  TextSession session; assert(session.configure(mode,1500.0f,rate));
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
      const int16_t sample=int16_t(std::lround((noisy&&locks?5000.0:12000.0)*std::cos(phase)+int(random32()%(noisy&&locks?5001:401))-(noisy&&locks?2500:200)));
      session.push(sample);
      if(!centerFound) {
        if(search.push(sample,center)) {
          assert(std::fabs(center-actualCenter)<0.1*toneSpacing(mode));
          centerFound=true;assert(timing.configure(mode,center,rate,true,clockPpm!=0));
        }
        continue;
      }
      SymbolMetrics met;
      const auto event=timing.push(sample,met);
      if(event==TimingEvent::Acquired){++locks;fec.reset();parser.reset();qualified.reset();qualifiedParser.reset();}
      else if(event==TimingEvent::Lost){++losses;fec.reset();parser.reset();qualified.reset();qualifiedParser.reset();centerFound=false;search.reset();}
      else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure) {
        SoftBit q[4]{};
        if(event==TimingEvent::Symbol)for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(met.soft[k]);
        else ++erasures;
        bool bits[2]{};
        const auto count=fec.push(q,bits);
        for(unsigned k=0;k<count;++k){const auto e=parser.push(bits[k]);if(isOctet(e))text+=char(e.byte);}
        QualifiedBit filtered[2]{};
        const auto countFiltered=qualified.push(q,filtered);
        for(unsigned k=0;k<countFiltered;++k) {
          if(filtered[k].event==QualityEvent::Closed)qualifiedParser.reset();
          if(filtered[k].event==QualityEvent::Bit) {
            const auto e=qualifiedParser.push(filtered[k].bit);if(isOctet(e))gated+=char(e.byte);
          }
        }
      }
    }
  }
  // Carrier-only zero flush can trigger Lost after the complete message.
  const std::string expected=mfsk_reference::kExpectedTail;
  const auto pos=text.find(expected);
  const auto gatedPos=gated.find(expected);
  const std::string presented=session.output().text();
  assert(session.output().size()<=TextOutput::kCapacity);
  assert(presented.find(expected)!=std::string::npos);
  if(gatedPos==std::string::npos)std::fprintf(stderr,"noisy=%d mode=%f locks=%u erasures=%u raw=%zu gated=%zu\nRAW=[%s]\nGATED=[%s]\n",noisy,double(toneSpacing(mode)),locks,erasures,text.size(),gated.size(),text.c_str(),gated.c_str());
  assert(gatedPos!=std::string::npos);
  assert(gated.size()-gatedPos-expected.size()<=3);
  for(size_t i=gatedPos+expected.size();i<gated.size();++i)assert(gated[i]=='\r'||gated[i]=='\x04');
  assert(locks==1&&losses<=1&&erasures==0&&pos!=std::string::npos);
  assert(text.size()-pos-expected.size()<=3); // only CR/EOT/CR after payload
  for(size_t i=pos+expected.size();i<text.size();++i)assert(text[i]=='\r'||text[i]=='\x04');
  if(noisy) std::printf("Fldigi noisy qualified trace: %.3f baud, %zu exact tail octets\n",double(toneSpacing(mode)),expected.size());
  else if(clockPpm) std::printf("Fldigi independent clock trace: %.3f baud, %+d ppm, %zu exact tail octets\n",double(toneSpacing(mode)),clockPpm,expected.size());
  else std::printf("Fldigi independently measured tone trace: %.3f baud, %+0.2f tones, %zu exact tail octets\n",
                  double(toneSpacing(mode)),double(shift),expected.size());
}


// Exercise the exact pair metric and its traceback-aligned window, without
// tone/timing acquisition. Independent encoder fixtures continue through
// distributed and contiguous erasures and deliberately wrong high-confidence data.
static void checkQualityWindows() {
  unsigned passed=0;
  for(unsigned seed=0;seed<32;++seed) {
    auto input=sequence(2400); EncoderFixture enc;
    Viterbi decoder; QualityGate gate;
    unsigned opened=0,closed=0,valid=0;
    bool previous=false;
    for(unsigned i=0;i<input.size();++i) {
      auto pair=enc.pair(input[i]);
      SoftBit a=pair[0]?120:-120,b=pair[1]?110:-110;
      if(i>200&&i<700&&i%53==0)a=-a;
      if(i>=350&&i<414&&i%8==6)a=b=0;
      if(i>=600&&i<608)a=b=0;
      // Noise mimicking a very strong signal. The later reference encoder
      // continues, so recovery after fresh clean evidence is observable.
      if(i>=800&&i<1400) {a=(random32()&1u)?127:-127;b=(random32()&1u)?127:-127;}
      auto bit=decoder.push(a,b);
      const auto q=decoder.quality();
      assert(q.evidence==unsigned(std::abs(int(a))+std::abs(int(b))));
      assert(q.loss<=2*q.evidence);
      auto result=gate.push(q,bit);
      if(gate.open()&&!previous)++opened;
      if(result.event==QualityEvent::Closed) {++closed;assert(!gate.open());}
      if(result.event==QualityEvent::Bit) {
        assert(i>=QualityGate::kWindow+QualityGate::kConfirm-2);
        // No erroneous output around corruption onset; gate must shut
        // before any of the intentionally corrupted future bits can emerge.
        assert(i-47<800 || i-47>=1400);
        assert(i-47<600 || i-47>=608);
        if(result.bit!=input[i-47])std::fprintf(stderr,"bad seed=%u i=%u loss=%u evidence=%u weak=%u\n",seed,i,gate.loss(),gate.evidence(),gate.weak());
        assert(result.bit==input[i-47]);
        ++valid;
      }
      if(i==500||i==750)assert(gate.open());
      if(i==647)assert(!gate.open());
      if(i==847||i==1200)assert(!gate.open());
      if(i==1600)assert(gate.open());
      previous=gate.open();
    }
    assert(opened==3&&closed==2&&valid>1000);
    decoder.reset();gate.reset();
    for(unsigned i=0;i<500;++i) {
      auto bit=decoder.push(0,0);
      assert(gate.push(decoder.quality(),bit).event==QualityEvent::Waiting);
    }
    ++passed;
  }
  // Strong completely random coded pairs, weak random soft evidence, and
  // continuous erasures must not open even when the Viterbi has a best path.
  for(unsigned trial=0;trial<64;++trial) {
    Viterbi decoder;QualityGate gate;
    for(unsigned i=0;i<2048;++i) {
      SoftBit a=(random32()&1u)?127:-127,b=(random32()&1u)?127:-127;
      if(trial%3==1){a=int8_t(int(random32()%41)-20);b=int8_t(int(random32()%41)-20);}
      if(trial%3==2)a=b=0;
      auto bit=decoder.push(a,b);
      assert(gate.push(decoder.quality(),bit).event==QualityEvent::Waiting);
    }
  }
  // Long no-evidence interval must close a previously good gate, and fresh
  // confirmation is mandatory after reset. Check invalid metric handling.
  QualityGate gate;
  for(unsigned i=0;i<200;++i)gate.push({254,0,0},{true,true});
  assert(gate.open());
  assert(gate.push({257,0,0},{true,true}).event==QualityEvent::Closed);
  assert(!gate.open() && gate.evidence()==0);
  for(unsigned i=0;i<200;++i)gate.push({254,0,0},{true,true});
  assert(gate.open());
  unsigned close=0;
  for(unsigned i=0;i<200;++i)close+=gate.push({0,0,2},{true,true}).event==QualityEvent::Closed;
  assert(close==1&&!gate.open());
  std::printf("MFSK quality windows: %u fade/error/recovery fixtures, 64 random/weak/erased streams; no gated corrupt bits; qualified=%zu B\n",passed,sizeof(QualifiedBitstream));
}

// These are strong, properly timed 16-tone signals but NOT encoded by the
// MFSK FEC. Test both direct symbol metrics and the real center/timing path,
// which should acquire this signal despite its unrelated coded data.
static void checkUnrelatedTones(Mode mode,uint32_t rate,unsigned trial) {
  ToneBank bank;CenterSearch search;SymbolTiming timing;QualifiedBitstream direct, acquired;
  TextSession session;assert(session.configure(mode,1500,rate));
  assert(bank.configure(mode,1500,rate));assert(search.configure(mode,1500,rate));
  const size_t n=bank.symbolSamples();std::vector<int16_t> audio(n);
  double phase=.45,phase2=.12;bool found=false;unsigned locks=0,aligned=0;
  for(unsigned i=0;i<1000;++i) {
    unsigned tone=random32()&15u,other=(tone+5+(random32()%6))&15u;
    double f=toneFrequency(mode,1500,tone),f2=toneFrequency(mode,1500,other);
    for(auto& x:audio) {
      phase+=6.283185307179586*f/rate;phase2+=6.283185307179586*f2/rate;
      if(phase>=6.283185307179586)phase-=6.283185307179586;
      if(phase2>=6.283185307179586)phase2-=6.283185307179586;
      const double second=trial==3?7500.0*std::cos(phase2):0.0;
      x=int16_t(std::lround(7500.0*std::cos(phase)+second+int(random32()%801)-400));
      session.push(x);
      if(!found){float center=0;if(search.push(x,center)){found=true;assert(timing.configure(mode,center,rate,true,true));}continue;}
      SymbolMetrics m;auto event=timing.push(x,m);
      if(event==TimingEvent::Acquired){++locks;acquired.reset();}
      else if(event==TimingEvent::Lost){acquired.reset();search.reset();found=false;}
      else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure) {
        SoftBit q[4]{};if(event==TimingEvent::Symbol){++aligned;for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(m.soft[k]);}
        QualifiedBit b[2];auto count=acquired.push(q,b);
        for(unsigned k=0;k<count;++k)assert(b[k].event!=QualityEvent::Bit);
      }
    }
    auto m=bank.analyse(audio.data(),n);
    SoftBit q[4]{};
    if(m.dominant)for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(m.soft[k]);
    QualifiedBit b[2];auto count=direct.push(q,b);
    for(unsigned k=0;k<count;++k)assert(b[k].event!=QualityEvent::Bit);
  }
  if(trial<3) {
    assert(locks==1&&aligned>800);
    assert(session.acquisitions()>=2&&session.losses()>=1); // quality timeout and new center search
  }
  assert(session.output().size()==0 && session.state()!=TextState::PicturePaused);
}


static void checkWrongMode(Mode expected,Mode transmitted,uint32_t rate) {
  CenterSearch search;SymbolTiming timing;QualifiedBitstream fec;
  TextSession session;assert(session.configure(expected,1500,rate));
  assert(search.configure(expected,1500,rate));
  const char* trace=transmitted==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
  bool found=false;double phase=.3;
  for(unsigned i=0;trace[i];++i) {
    unsigned tone=trace[i]<='9'?trace[i]-'0':trace[i]-'a'+10;
    double f=toneFrequency(transmitted,1500,tone);
    for(unsigned j=0;j<samplesPerSymbol(transmitted,rate);++j) {
      phase+=6.283185307179586*f/rate;if(phase>=6.283185307179586)phase-=6.283185307179586;
      int16_t x=int16_t(std::lround(10000*std::cos(phase)+int(random32()%401)-200));
      session.push(x);
      if(!found){float center=0;if(search.push(x,center)){found=true;assert(timing.configure(expected,center,rate,true,true));}continue;}
      SymbolMetrics m;auto event=timing.push(x,m);
      if(event==TimingEvent::Acquired)fec.reset();
      else if(event==TimingEvent::Lost){fec.reset();search.reset();found=false;}
      else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure) {
        SoftBit q[4]{};if(event==TimingEvent::Symbol)for(unsigned k=0;k<4;++k)q[k]=quantizeSoft(m.soft[k]);
        QualifiedBit b[2];auto count=fec.push(q,b);
        for(unsigned k=0;k<count;++k)assert(b[k].event!=QualityEvent::Bit);
      }
    }
  }
  assert(session.output().size()==0 && session.state()!=TextState::PicturePaused);
}


static void sendOutput(TextOutput& out,const std::string& str) {
  for(unsigned char c:str)out.accept({c>=32&&c<=126?VaricodeKind::TextOctet:VaricodeKind::Control,c});
}
static void checkTextOutput() {
  TextOutput out;
  sendOutput(out,"One\r\nTwo\rThree\nFour\n\n");
  assert(std::string(out.text())=="One\nTwo\nThree\nFour\n\n");
  out.reset();
  const std::string ordinary="Pic? Picture Pic:0x9; Pic:9x0; Pic:4096x10; Pic:20x5Cp3; Pic:9X7; PPiPiPPicX";
  sendOutput(out,ordinary);
  assert(std::string(out.text())==ordinary&&!out.picturePaused());
  for(const char* marker:{"Pic:1x1;","Pic:4095x4095C;","Pic:320x240p4;","Pic:12x34Cp2;","Pic:9x9Cp8;"}) {
    out.reset();sendOutput(out,"BEFORE ");sendOutput(out,marker);
    assert(out.picturePaused() && std::string(out.text())=="BEFORE ");
    auto rev=out.revision();sendOutput(out,"NOT TEXT");
    assert(out.revision()==rev);
    out.resume();sendOutput(out,"AFTER");assert(std::string(out.text())=="BEFORE \nAFTER");
  }
  out.reset();sendOutput(out,"first Pic:30");out.boundary();sendOutput(out,"x40; second");
  assert(!out.picturePaused()&&std::string(out.text())=="first \nx40; second");
  out.reset();sendOutput(out,"abcP");out.accept({VaricodeKind::Control,4});
  sendOutput(out,"again");assert(std::string(out.text())=="abcP\nagain");
  for(unsigned c=0;c<256;++c) {
    out.reset();out.accept({(c>=32&&c<=126)||c>=160?VaricodeKind::TextOctet:VaricodeKind::Control,uint8_t(c)});
    if(c=='P')out.accept({VaricodeKind::Control,4});
    if(c>=32&&c<=126)assert(out.size()==1&&out.text()[0]==char(c));
    else if(c==10||c==13)assert(std::string(out.text())=="\n");
    else assert(out.size()==0);
  }
  // 1000 bounded suffix tests against independent std::string history.
  out.reset();std::string expected;
  for(unsigned i=0;i<1000;++i) {
    unsigned n=random32()%85+1;
    for(unsigned j=0;j<n;++j) {
      char c=char(32+random32()%95);if(c=='P')c='Q';
      out.accept({VaricodeKind::TextOctet,uint8_t(c)});expected+=c;
    }
    if(expected.size()>384)expected.erase(0,expected.size()-384);
    assert(out.size()==expected.size() && expected==out.text() && out.text()[out.size()]==0);
  }
  std::printf("MFSK text output: all 256 octets, 5 picture headers, malformed/gap/CRLF cases, 1000 rolling buffer fixtures\n");
}

// Independent continuous tone rendering. This helper exercises only the
// session's public sample entry, gap, stop and explicit resume.
static void feedReference(TextSession& session,Mode mode,uint32_t rate,unsigned begin=0,unsigned count=100000) {
  const char* trace=mode==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
  const unsigned length=unsigned(std::strlen(trace));
  double phase=.45;
  for(unsigned i=begin;i<length && i-begin<count;++i) {
    unsigned tone=trace[i]<='9'?trace[i]-'0':trace[i]-'a'+10;
    const double f=toneFrequency(mode,1500,tone);
    for(unsigned j=0;j<samplesPerSymbol(mode,rate);++j) {
      phase+=6.283185307179586*f/rate;if(phase>=6.283185307179586)phase-=6.283185307179586;
      session.push(int16_t(std::lround(11000*std::cos(phase)+int(random32()%401)-200)));
    }
  }
}
static void checkTextSessionLifecycle(Mode mode,uint32_t rate) {
  TextSession session;
  assert(!session.configure(mode,1500,1234));assert(session.state()==TextState::Idle);
  assert(!session.configure(mode,std::numeric_limits<float>::quiet_NaN(),rate));
  assert(session.configure(mode,1500,rate));
  for(unsigned i=0;i<5000;++i)session.push(0);
  assert(session.output().size()==0&&!session.resumePicture());
  // Reset after partially decoded text; no stale FEC/parser data is used.
  feedReference(session,mode,rate,0,750);
  const auto before=std::string(session.output().text());
  assert(!before.empty());
  // A real timing loss during silence must also restart center acquisition.
  const unsigned n=samplesPerSymbol(mode,rate);
  for(unsigned i=0;i<12*n;++i)session.push(0);
  assert(session.state()==TextState::CenterSearch && session.losses()>=1);
  const auto retained=std::string(session.output().text());
  session.gap();assert(session.state()==TextState::CenterSearch&&session.centerHz()==0);
  assert(std::string(session.output().text())==retained);
  auto rev=session.output().revision();
  for(unsigned i=0;i<1000;++i)session.push(0);
  assert(session.output().revision()==rev);
  session.gap();feedReference(session,mode,rate);
  assert(std::string(session.output().text()).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  assert(session.losses()>=3&&session.acquisitions()>=2);
  // No additional text after stop; explicit configure clears history.
  session.stop();rev=session.output().revision();
  feedReference(session,mode,rate);
  assert(session.state()==TextState::Idle&&session.output().revision()==rev);
  assert(session.configure(mode,1500,rate)&&session.output().size()==0&&session.losses()==0);
}
static void checkPictureSession(Mode mode,uint32_t rate) {
  TextSession session;assert(session.configure(mode,1500,rate));
  std::vector<bool> bits=sequence(1400);bits.resize(bits.size()+32,false);
  const std::string msg="BEFORE IMAGE CHECK. Pic:320x240Cp4; DO NOT DISPLAY THIS TEXT";
  for(unsigned char c:msg)appendWord(bits,c);
  bits.push_back(true);bits.resize(bits.size()+300+(bits.size()&1u),false);
  EncoderFixture enc;TxInterleaveFixture tx;
  static constexpr unsigned toneLabel[16]={0,1,3,2,7,6,4,5,15,14,12,13,8,9,11,10};
  double phase=.9;
  for(unsigned i=0;i<bits.size();i+=2) {
    const auto a=enc.pair(bits[i]),b=enc.pair(bits[i+1]);
    const unsigned w=tx.word(a[0]*8+a[1]*4+b[0]*2+b[1]);
    const double f=toneFrequency(mode,1500,toneLabel[w]);
    for(unsigned j=0;j<samplesPerSymbol(mode,rate);++j) {
      phase+=6.283185307179586*f/rate;if(phase>=6.283185307179586)phase-=6.283185307179586;
      session.push(int16_t(std::lround(10000*std::cos(phase)+int(random32()%401)-200)));
    }
  }
  const auto text=std::string(session.output().text());
  assert(session.state()==TextState::PicturePaused && text.find("BEFORE IMAGE CHECK. ")!=std::string::npos);
  assert(text.find("Pic:")==std::string::npos&&text.find("DO NOT DISPLAY")==std::string::npos);
  session.gap();feedReference(session,mode,rate);
  assert(session.state()==TextState::PicturePaused&&text==session.output().text());
  assert(session.resumePicture()&&session.state()==TextState::CenterSearch);
  feedReference(session,mode,rate);
  assert(std::string(session.output().text()).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  assert(!session.resumePicture());
}

static void checkPcmQueue() {
  PcmQueue q; PcmBlock block;
  int16_t input[PcmBlock::kSamples]{};
  assert(!q.tryPop(block));
  // Full capacity, no overwrite or borrow alias; overflow and malformed
  // inputs mark the very next accepted block, not earlier queued blocks.
  for(unsigned i=0;i<PcmQueue::kCapacity;++i) {
    std::fill_n(input,PcmBlock::kSamples,int16_t(i));
    assert(q.tryPush(input,PcmBlock::kSamples,int64_t(i)*6000));
  }
  std::fill_n(input,PcmBlock::kSamples,int16_t(-1));
  assert(!q.tryPush(input,PcmBlock::kSamples,96000));
  assert(!q.tryPush(nullptr,PcmBlock::kSamples,96000));
  assert(q.tryPop(block)&&!block.gapBefore&&block.samples[23]==0);
  assert(q.tryPush(input,PcmBlock::kSamples,102000));
  for(unsigned i=1;i<PcmQueue::kCapacity;++i) {
    assert(q.tryPop(block)&&!block.gapBefore&&block.startUs==int64_t(i)*6000);
    for(auto x:block.samples)assert(x==int16_t(i));
  }
  assert(q.tryPop(block)&&block.gapBefore&&block.samples[23]==-1);
  assert(!q.tryPop(block));
  assert(!q.tryPush(input,23,108000));
  assert(q.tryPush(input,24,114000));assert(q.tryPop(block)&&block.gapBefore);
  assert(q.tryPush(input,24,120000,true));assert(q.tryPop(block)&&block.gapBefore);
  assert(q.tryPush(input,24,126000));assert(q.tryPop(block)&&!block.gapBefore);
  assert(q.tryPush(input,24,132000));q.resetQuiescent();assert(!q.tryPop(block));
  PcmContinuity clock(1000);
  block.gapBefore=false;block.startUs=0;assert(!clock.observe(block));
  block.startUs=7000;assert(!clock.observe(block));
  block.startUs=12000;assert(!clock.observe(block));
  block.startUs=19001;assert(clock.observe(block));
  block.startUs=19001;assert(clock.observe(block));
  block.startUs=-800000;assert(clock.observe(block));
  block.startUs=std::numeric_limits<int64_t>::min();assert(clock.observe(block));
  block.startUs=std::numeric_limits<int64_t>::max();assert(clock.observe(block));
  clock.reset();assert(!clock.observe(block));
  // Independent FIFO model under many alternating fills and drains.
  std::vector<PcmBlock> expected;bool pending=false;
  uint32_t prng=0x9aca311u;unsigned accepted=0,dropped=0;
  for(unsigned i=0;i<100000;++i) {
    prng^=prng<<13;prng^=prng>>17;prng^=prng<<5;
    if((prng&7u)<5u) {
      for(unsigned j=0;j<24;++j)input[j]=int16_t((i+j)%32000);
      const bool valid=(prng%113u)!=0,sourceGap=(prng%127u)==0;
      const bool ok=valid&&expected.size()<PcmQueue::kCapacity;
      assert(q.tryPush(input,valid?24:23,int64_t(i)*6000,sourceGap)==ok);
      if(ok) {
        PcmBlock e;std::memcpy(e.samples,input,sizeof(input));
        e.startUs=int64_t(i)*6000;e.gapBefore=pending||sourceGap;
        expected.push_back(e);pending=false;++accepted;
      } else {pending=true;++dropped;}
    } else {
      assert(q.tryPop(block)==!expected.empty());
      if(!expected.empty()) {
        const auto e=expected.front();expected.erase(expected.begin());
        assert(block.startUs==e.startUs&&block.gapBefore==e.gapBefore);
        assert(std::memcmp(block.samples,e.samples,sizeof(input))==0);
      }
    }
  }
  assert(accepted>10000&&dropped>10000);
  std::printf("MFSK bounded PCM queue: 100000 model operations, %u accepted / %u dropped; queue=%zu B\n",accepted,dropped,sizeof(PcmQueue));
}

static void checkQueuedSession(Mode mode) {
  PcmQueue queue;PcmContinuity continuity(1000);TextSession direct,queued;
  assert(direct.configure(mode,1500,4000)&&queued.configure(mode,1500,4000));
  double phase=.45;int64_t time=0;int16_t block[PcmBlock::kSamples]{};
  unsigned n=0,blocks=0;
  // Actual PCM -> queue -> worker-owned session, no padding, arbitrary
  // symbol/block alignment and variable bounded queue depth.
  for(const char* trace=mfsk_reference::kToneTrace16And32;*trace;++trace) {
    unsigned tone=*trace<='9'?*trace-'0':*trace-'a'+10;
    double f=toneFrequency(mode,1500,tone);
    for(unsigned j=0;j<samplesPerSymbol(mode,4000);++j) {
      phase+=6.283185307179586*f/4000;if(phase>=6.283185307179586)phase-=6.283185307179586;
      block[n++]=int16_t(std::lround(11000*std::cos(phase)));
      if(n==24) {
        assert(queue.tryPush(block,n,time));time+=6000;
        for(auto x:block)direct.push(x);
        n=0;
        if(++blocks%11==0)while(processOnePcmBlock(queue,continuity,queued)){}
      }
    }
  }
  while(processOnePcmBlock(queue,continuity,queued)){}
  assert(std::string(queued.output().text())==direct.output().text());
  assert(std::string(queued.output().text()).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  const auto losses=queued.losses();
  // Explicit transport loss must restart acquisition without joining text.
  std::fill_n(block,24,int16_t(0));
  for(unsigned i=0;i<16;++i){assert(queue.tryPush(block,24,time));time+=6000;}
  assert(!queue.tryPush(block,24,time));time+=6000;
  while(processOnePcmBlock(queue,continuity,queued)){}
  assert(queue.tryPush(block,24,time));
  assert(processOnePcmBlock(queue,continuity,queued));
  assert(queued.losses()>losses&&queued.state()==TextState::CenterSearch);
  assert(!processOnePcmBlock(queue,continuity,queued));
}

static void checkRxGateAndAssembly() {
  EpochGate gate;assert(gate.closedAndIdle()&&!gate.tryEnter(0));
  assert(gate.open(1)&&gate.tryEnter(1)&&!gate.tryEnter(1));
  assert(!gate.tryEnter(2));gate.close();
  assert(!gate.closedAndIdle()&&!gate.open(2)&&!gate.tryEnter(1));
  gate.leave();assert(gate.closedAndIdle()&&gate.open(2));
  assert(!gate.tryEnter(1)&&gate.tryEnter(2));gate.leave();gate.close();
  assert(gate.closedAndIdle()&&!gate.open(0)&&!gate.open(UINT32_MAX));

  PcmQueue q;PcmAssembler a;PcmBlock b;
  assert(!a.configureQuiescent(126)&&a.configureQuiescent(20));
  uint64_t seq=0;int64_t t=0;
  auto sample=[&](int16_t x,bool gap=false) {
    auto r=a.push(q,x,seq,t,gap);++seq;t+=250;return r;
  };
  for(int i=0;i<24;++i)assert(sample(int16_t(i))==(i<23?InputResult::Buffered:InputResult::Queued));
  assert(q.tryPop(b)&&!b.gapBefore&&b.startUs==0);
  for(unsigned i=0;i<24;++i)assert(b.samples[i]==int16_t(i));
  // Discard a partial prefix at a missing sample or timing jump.
  for(int i=0;i<7;++i)assert(sample(-1)==InputResult::Buffered);
  ++seq;t+=250;
  for(int i=0;i<24;++i)assert(sample(int16_t(i+100))==(i<23?InputResult::Buffered:InputResult::Queued));
  assert(q.tryPop(b)&&b.gapBefore);
  for(unsigned i=0;i<24;++i)assert(b.samples[i]==int16_t(i+100));
  for(int i=0;i<4;++i)assert(sample(-2)==InputResult::Buffered);
  t+=21; // outside tolerance even with contiguous sequence
  for(int i=0;i<24;++i)assert(sample(int16_t(i+200))==(i<23?InputResult::Buffered:InputResult::Queued));
  assert(q.tryPop(b)&&b.gapBefore);
  for(unsigned i=0;i<24;++i)assert(b.samples[i]==int16_t(i+200));
  // Negative, duplicates, backwards observations are discarded, not used
  // as the anchor of a new segment. Explicit source gap permits rebase.
  assert(a.push(q,666,seq,t-250)==InputResult::Invalid);
  assert(a.push(q,666,seq-1,t)==InputResult::Invalid);
  assert(a.push(q,666,seq-2,t)==InputResult::Invalid);
  assert(a.push(q,666,seq,-1)==InputResult::Invalid);
  seq=0;t=0;
  for(int i=0;i<24;++i)assert(sample(int16_t(i+300),i==0)==(i<23?InputResult::Buffered:InputResult::Queued));
  assert(q.tryPop(b)&&b.gapBefore&&b.startUs==0);
  for(unsigned i=0;i<24;++i)assert(b.samples[i]==int16_t(i+300));
  // Natural uint64 index rollover is continuous, no signed-overflow path.
  assert(a.configureQuiescent(0));seq=UINT64_MAX-8;t=10000;
  for(int i=0;i<24;++i)assert(sample(int16_t(i))==(i<23?InputResult::Buffered:InputResult::Queued));
  assert(q.tryPop(b)&&!b.gapBefore);
  // Fill queue then drop one full block, retain subsequent gap marker.
  for(unsigned k=0;k<17;++k)
    for(unsigned i=0;i<24;++i)assert(sample(int16_t(k))==(i<23?InputResult::Buffered:k<16?InputResult::Queued:InputResult::Dropped));
  assert(q.tryPop(b)&&!b.gapBefore);
  for(unsigned i=0;i<24;++i)assert(sample(99)==(i<23?InputResult::Buffered:InputResult::Queued));
  for(unsigned k=1;k<16;++k){assert(q.tryPop(b)&&!b.gapBefore);assert(b.samples[23]==int16_t(k));}
  assert(q.tryPop(b)&&b.gapBefore&&b.samples[23]==99&&!q.tryPop(b));
}

static void checkRxRuntime(Mode mode) {
  RxRuntime rx;RxSnapshot snap;TextSession direct;
  assert(!rx.start(Mode::Mfsk64,1500,20,1000));
  assert(!rx.start(mode,1500,126,1000));
  assert(!rx.start(mode,1500,20,3001));
  assert(!rx.start(mode,NAN,20,1000));
  const auto epoch=rx.start(mode,1500,20,1000);
  assert(epoch&&!rx.start(mode,1500,20,1000)&&!rx.finishStop(epoch));
  assert(rx.snapshot(epoch,snap)&&snap.epoch==epoch&&!snap.hasBlock&&!snap.text[0]);
  assert(direct.configure(mode,1500,4000));
  uint64_t seq=0;int64_t stamp=0;double phase=.45;
  int16_t block[24];unsigned n=0,blocks=0;
  for(const char* trace=mfsk_reference::kToneTrace16And32;*trace;++trace) {
    const unsigned tone=*trace<='9'?*trace-'0':*trace-'a'+10;
    const double f=toneFrequency(mode,1500,tone);
    for(unsigned j=0;j<samplesPerSymbol(mode,4000);++j) {
      phase+=6.283185307179586*f/4000;if(phase>=6.283185307179586)phase-=6.283185307179586;
      const auto x=int16_t(std::lround(11000*std::cos(phase)));
      block[n++]=x;
      auto r=rx.submit(epoch,x,seq++,stamp);stamp+=250;
      assert(r==(n==24?InputResult::Queued:InputResult::Buffered));
      if(n==24) {
        for(auto v:block)direct.push(v);
        n=0;
        if(++blocks%11==0)while(rx.processOne(epoch)){}
      }
    }
  }
  while(rx.processOne(epoch)){}
  assert(rx.snapshot(epoch,snap)&&snap.hasBlock&&snap.acquisitions>0);
  assert(std::string(snap.text)==direct.output().text());
  assert(std::string(snap.text).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  const auto before=snap.losses;
  // Real missing index within a partly filled input block resets the
  // entire downstream session when the next valid full block arrives.
  ++seq;stamp+=250;
  for(unsigned i=0;i<24;++i){auto r=rx.submit(epoch,0,seq++,stamp);stamp+=250;assert(r==(i<23?InputResult::Buffered:InputResult::Queued));}
  assert(rx.processOne(epoch)&&rx.snapshot(epoch,snap));
  assert(snap.losses>before&&snap.state==TextState::CenterSearch);
  assert(!rx.requestStop(epoch+1)&&rx.requestStop(epoch));
  assert(rx.submit(epoch,0,seq,stamp)==InputResult::Inactive);
  assert(!rx.processOne(epoch)&&!rx.snapshot(epoch,snap));
  assert(!rx.start(mode,1500,20,1000)&&rx.finishStop(epoch));
  auto next=rx.start(mode,1500,20,1000);
  assert(next!=0&&next!=epoch);
  assert(rx.submit(epoch,0,0,0)==InputResult::Inactive&&!rx.processOne(epoch));
  assert(!rx.snapshot(epoch,snap)&&!rx.requestStop(epoch)&&!rx.finishStop(epoch));
  assert(rx.snapshot(next,snap)&&snap.epoch==next&&!snap.hasBlock&&!snap.text[0]);
  for(char x:snap.text)assert(x==0);
  assert(!rx.processOne(next)&&rx.requestStop(next)&&rx.finishStop(next));
}

static void checkQualifiedGridTransport() {
  PcmQueue q;PcmAssembler assembler;PcmBlock b;
  assert(assembler.configureQuiescent(20,true));
  uint64_t seq=UINT64_MAX-30;int64_t time=1000;
  auto push=[&](unsigned missing=0,unsigned declared=0,int jitter=0,bool rebase=false) {
    seq+=missing;time+=250*missing+jitter;
    auto r=assembler.push(q,123,seq++,time,rebase,declared);
    time+=250;return r;
  };
  auto fill=[&](unsigned k){for(unsigned i=0;i<k;++i)push();};
  fill(23);assert(push(8,8)==InputResult::Queued);
  assert(q.tryPop(b)&&b.gridKnown&&!b.gapBefore&&b.missingBefore[23]==8);
  assert(b.lastSequence-b.firstSequence==31&&b.endUs-b.startUs==31*250);
  PcmContinuity clock(1000,20);assert(!clock.observe(b));
  const uint64_t previous=b.lastSequence;const int64_t end=b.endUs;
  // Known gap immediately across a queue boundary (including index wrap).
  assert(push(4,4,10)==InputResult::Buffered);fill(23);
  assert(q.tryPop(b)&&b.missingBefore[0]==4&&!b.gapBefore);
  assert(b.firstSequence-previous==5&&b.startUs-end==1260);
  assert(!clock.observe(b));
  // Timestamp/index/declaration mismatch, oversized and unknown gaps:
  // discard the partial block and mark exactly the next accepted block.
  for(unsigned kind=0;kind<6;++kind) {
    fill(5);
    if(kind==0)push(1,0); // unknown even though index/time agree
    if(kind==1)push(4,3);
    if(kind==2)push(8,8,21);
    if(kind==3)push(9,9);
    if(kind==4)push(0,1);
    if(kind==5)push(0,0,0,true);
    fill(23);
    assert(q.tryPop(b)&&b.gapBefore&&b.missingBefore[0]==0&&clock.observe(b));
  }
  // Queue overflow remains a hard gap; never convert a dropped block
  // into a short loss even when the subsequent source gap is qualified.
  for(unsigned i=0;i<17;++i)fill(24);
  for(unsigned i=0;i<16;++i){assert(q.tryPop(b));assert(!clock.observe(b));}
  assert(!q.tryPop(b));push(1,1);fill(23);
  assert(q.tryPop(b)&&b.gapBefore&&b.missingBefore[0]==1&&clock.observe(b));
  // Malformed externally assembled metadata must not become evidence.
  b.missingBefore[1]=9;assert(!q.tryPushGrid(b));
  b.missingBefore[1]=0;b.gapBefore=false;
  assert(q.tryPushGrid(b)&&q.tryPop(b)&&b.gapBefore);
  b.lastSequence++;assert(!q.tryPushGrid(b));
  b.lastSequence--;b.endUs=b.startUs;assert(!q.tryPushGrid(b));
  b.endUs=b.startUs+5750+461;assert(!q.tryPushGrid(b,20));
  b.endUs=b.startUs+5750;assert(!q.tryPushGrid(b,126));
  // Independent consumer verification catches false contiguous claim.
  clock.reset();b.gapBefore=false;b.endUs=b.startUs+5750;b.missingBefore[0]=0;
  assert(!clock.observe(b));b.firstSequence=b.lastSequence+1;b.lastSequence=b.firstSequence+23;
  b.startUs=b.endUs+300;b.endUs=b.startUs+5750;
  assert(clock.observe(b));
  // Opt-in is mandatory, including a correctly declared/indexed/timed gap.
  assert(assembler.configureQuiescent(20,false));
  fill(5);push(8,8);fill(23);
  assert(q.tryPop(b)&&b.gapBefore&&!b.gridKnown&&!b.missingBefore[0]);
}

static void checkRuntimeObservedReference(Mode mode,unsigned period,unsigned offset,unsigned hole,
                                          int ppm,float shift,bool noisy) {
  RxRuntime rx;RxSnapshot snap;TextSession direct;
  const auto epoch=rx.start(mode,1500,20,1000,true);
  assert(epoch&&direct.configure(mode,1500,4000,true));
  const auto n=samplesPerSymbol(mode,4000);
  const double ratio=1.+ppm/1.e6,center=(1500.+shift*toneSpacing(mode))/ratio;
  uint64_t seq=UINT64_MAX-327;int64_t stamp=10000;
  std::size_t pos=0,previousEnd=0;double phase=.45;uint32_t noise=0x5ca1ab1e;
  unsigned pending=0,num=0,blocks=0;
  int16_t observed[24]{};unsigned missing[24]{};
  const char* trace=mfsk_reference::kToneTrace16And32;
  for(unsigned sym=0;trace[sym];++sym) {
    const unsigned tone=trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10;
    const auto end=std::size_t(std::lround((sym+1)*n*ratio)),length=end-previousEnd;previousEnd=end;
    for(std::size_t j=0;j<length;++j,++pos,++seq,stamp+=250) {
      phase+=6.283185307179586*(center+(double(tone)-7.5)*toneSpacing(mode)/ratio)/4000;
      if(phase>=6.283185307179586)phase-=6.283185307179586;
      noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
      if((pos+offset)%period<hole){++pending;continue;}
      const int16_t x=int16_t(std::lround(11000*std::cos(phase)+(noisy?int(noise%1201)-600:0)));
      const auto result=rx.submit(epoch,x,seq,stamp,false,pending);
      observed[num]=x;missing[num++]=pending;pending=0;
      assert(result==(num==24?InputResult::Queued:InputResult::Buffered));
      if(num==24) {
        for(unsigned i=0;i<24;++i){direct.missingSamples(missing[i]);direct.push(observed[i]);}
        num=0;if(++blocks%11==0)while(rx.processOne(epoch)){}
      }
    }
  }
  while(rx.processOne(epoch)){}
  assert(rx.snapshot(epoch,snap)&&snap.hasBlock);
  assert(snap.acquisitions==1&&snap.losses==0&&snap.observedSymbols>0);
  assert(snap.observedSymbols==direct.observedSymbols());
  assert(std::string(snap.text)==direct.output().text());
  assert(std::string(snap.text).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  // Long unknown gap after a successful reception must force a reset.
  seq+=9;stamp+=2250;
  for(unsigned i=0;i<24;++i)rx.submit(epoch,0,seq++,stamp+250*i,false,i?0:9);
  while(rx.processOne(epoch)){}
  assert(rx.snapshot(epoch,snap)&&snap.losses==1&&snap.state==TextState::CenterSearch);
  assert(rx.requestStop(epoch)&&rx.finishStop(epoch));
  const auto next=rx.start(mode,1500,20,1000,true);
  assert(next&&next!=epoch&&rx.submit(epoch,0,seq,stamp,false,1)==InputResult::Inactive);
  assert(rx.snapshot(next,snap)&&!snap.hasBlock&&!snap.observedSymbols&&!snap.text[0]);
  assert(rx.requestStop(next)&&rx.finishStop(next));
}

static void checkRuntimeObservedStreams() {
  unsigned count=0;
  checkQualifiedGridTransport();
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32}) {
    for(unsigned period:{2000u,4000u,8192u})for(unsigned off:{37u,119u})
      for(unsigned hole:{1u,4u,8u}){checkRuntimeObservedReference(mode,period,off,hole,0,0,false);++count;}
    for(int ppm:{-4000,4000})for(float shift:{-1.37f,1.63f}) {
      checkRuntimeObservedReference(mode,2000,37,8,ppm,shift,true);++count;
    }
  }
  std::printf("MFSK qualified real-position transport: %u exact queued reference texts; runtime=%zu B queue=%zu B block=%zu B snapshot=%zu B\n",
              count,sizeof(RxRuntime),sizeof(PcmQueue),sizeof(PcmBlock),sizeof(RxSnapshot));
}

static void checkCaptureGridBoundaries() {
  CaptureGrid g;
  assert(!g.start(-1)&&!g.start(INT64_MAX)&&!g.start(0,{126,1})&&
         !g.start(0,{30,96})&&!g.start(0,{0,0}));
  assert(g.start(1000,{25,75},UINT64_MAX-2)&&!g.start(1000));
  struct Seen {int16_t pcm;uint64_t sequence;int64_t stamp;bool gap;unsigned missing;};
  std::vector<Seen> seen;
  unsigned attempts=0;int64_t now=0;
  auto adc=[&](){++attempts;return AdcObservation{AdcReadStatus::Observed,123,now+3,now+22};};
  auto sink=[&](int16_t x,uint64_t seq,int64_t t,bool gap,unsigned m){
    seen.push_back({x,seq,t,gap,m});return InputResult::Buffered;};
  auto poll=[&](int64_t time){now=time;return g.poll(now,adc,sink);};
  assert(poll(999)==CaptureStep::Waiting&&attempts==0);
  assert(poll(1000)==CaptureStep::Observed&&seen.size()==1&&seen.back().stamp==1022);
  assert(poll(1300)==CaptureStep::Skipped&&attempts==1&&g.nextDeadlineUs()==1500);
  assert(poll(1501)==CaptureStep::Observed&&seen.back().sequence==UINT64_MAX&&
         seen.back().missing==1&&!seen.back().gap&&seen.back().stamp==1523);
  assert(poll(1750)==CaptureStep::Observed&&seen.back().sequence==0&&!seen.back().missing);
  // A real timeout within the scheduled interval; never submit sentinel PCM.
  auto timeout=[&](){++attempts;return AdcObservation{AdcReadStatus::Timeout,32767,2003,2020};};
  assert(g.poll(2000,timeout,sink)==CaptureStep::Missing&&seen.size()==3);
  assert(poll(2500)==CaptureStep::Observed&&seen.back().missing==2&&!seen.back().gap);
  // Nine expired scheduled slots: hard reset, not a purported short loss.
  assert(poll(5000)==CaptureStep::Observed&&seen.back().gap&&!seen.back().missing);
  // Too-late conversion start, or excessive conversion duration, even if OK:
  // discard the actual payload and require a hard boundary at next good sample.
  auto late=[&](){++attempts;return AdcObservation{AdcReadStatus::Observed,-222,5276,5292};};
  auto longRead=[&](){++attempts;return AdcObservation{AdcReadStatus::Observed,-333,5501,5577};};
  const auto count=seen.size();
  assert(g.poll(5250,late,sink)==CaptureStep::Rejected);
  assert(g.poll(5500,longRead,sink)==CaptureStep::Rejected&&seen.size()==count);
  assert(poll(5750)==CaptureStep::Observed&&seen.back().gap&&!seen.back().missing);
  auto c=g.countersQuiescent();
  assert(c.missed==14&&c.timeouts==1&&c.ambiguous==2&&c.maxReadUs==76&&c.maxStartLateUs==26);
  assert(poll(5700)==CaptureStep::Fault&&!g.active()); // backwards clock, no read
  assert(poll(6000)==CaptureStep::Inactive);
  assert(g.start(6000));auto invalid=[&](){return AdcObservation{AdcReadStatus::Observed,0,5999,6010};};
  assert(g.poll(6000,invalid,sink)==CaptureStep::Fault);
  assert(g.start(7000));auto hard=[&](){return AdcObservation{AdcReadStatus::Fault,0,7000,7010};};
  assert(g.poll(7000,hard,sink)==CaptureStep::Fault);
  assert(g.start(8000));
  auto stale=[&](int16_t,uint64_t,int64_t,bool,unsigned){return InputResult::Inactive;};
  now=8000;assert(g.poll(now,adc,stale)==CaptureStep::Inactive&&!g.active());
  assert(g.start(9000));
  auto invalidSink=[&](int16_t,uint64_t,int64_t,bool,unsigned){return InputResult::Invalid;};
  now=9000;assert(g.poll(now,adc,invalidSink)==CaptureStep::Rejected);
  assert(poll(9250)==CaptureStep::Observed&&seen.back().gap);
  g.stop();assert(g.start(10000));
  auto drop=[&](int16_t,uint64_t,int64_t,bool,unsigned){return InputResult::Dropped;};
  now=10000;assert(g.poll(now,adc,drop)==CaptureStep::Rejected&&g.countersQuiescent().dropped==1);
  assert(poll(10250)==CaptureStep::Observed&&!seen.back().gap); // queue owns overflow marker
  g.stop();
  // Extreme forward jump is O(1), saturates metrics, no catch-up read loop.
  assert(g.start(0));const auto before=attempts;
  assert(poll(int64_t(UINT32_MAX)*250+250)==CaptureStep::Observed&&attempts==before+1);
  assert(g.countersQuiescent().missed==UINT32_MAX&&seen.back().gap);
  g.stop();assert(g.start(INT64_MAX-250));
  now=INT64_MAX;assert(g.poll(now,adc,sink)==CaptureStep::Fault&&!g.active());
}

static void checkScheduledReference(Mode mode,unsigned hole,unsigned offset,bool timeouts) {
  CaptureGrid g;RxRuntime rx;RxSnapshot snap;
  const auto epoch=rx.start(mode,1500,20,1000,true);
  const int64_t first=10000;
  assert(epoch&&g.start(first,{25,75},UINT64_MAX-40));
  std::size_t sampleIndex=0,submitted=0;double phase=.45;unsigned missing=0;
  uint32_t noise=0x5ca1ab1e;
  const unsigned n=samplesPerSymbol(mode,4000);
  const char* trace=mfsk_reference::kToneTrace16And32;
  unsigned expectedMissed=0;
  for(unsigned sym=0;trace[sym];++sym){
    const unsigned tone=trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10;
    const double f=toneFrequency(mode,1500,tone);
    for(unsigned j=0;j<n;++j,++sampleIndex){
      phase+=6.283185307179586*f/4000;if(phase>=6.283185307179586)phase-=6.283185307179586;
      noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
      const int16_t pcm=int16_t(std::lround(1500*std::cos(phase)+int(noise%81)-40));
      const bool absent=(sampleIndex+offset)%2000<hole;
      if(absent){++missing;++expectedMissed;if(!timeouts)continue;}
      const int64_t now=first+static_cast<int64_t>(sampleIndex)*250;
      auto reader=[&](){return AdcObservation{absent?AdcReadStatus::Timeout:AdcReadStatus::Observed,
                           absent?int16_t(32767):pcm,now+3,now+20+int(noise%9)};};
      auto sink=[&](int16_t x,uint64_t seq,int64_t stamp,bool gap,unsigned m){
        assert(!absent&&!gap&&m==missing&&x==pcm&&seq==UINT64_MAX-40+sampleIndex&&stamp>=now+20&&stamp<=now+28);
        missing=0;++submitted;return rx.submit(epoch,x,seq,stamp,gap,m);};
      const auto step=g.poll(now,reader,sink);
      assert(step==(absent?CaptureStep::Missing:CaptureStep::Observed));
      if(!absent&&submitted%240==0)while(rx.processOne(epoch)){}
    }
  }
  while(rx.processOne(epoch)){}
  assert(rx.snapshot(epoch,snap)&&snap.acquisitions==1&&!snap.losses&&snap.observedSymbols>0);
  assert(std::string(snap.text).find(mfsk_reference::kExpectedTail)!=std::string::npos);
  const auto c=g.countersQuiescent();
  assert(c.observed==submitted&&c.missed==expectedMissed&&!c.ambiguous&&!c.dropped);
  assert(c.timeouts==(timeouts?expectedMissed:0));
  g.stop();assert(rx.requestStop(epoch)&&rx.finishStop(epoch));
}

static void checkScheduledCapture() {
  checkCaptureGridBoundaries();
  unsigned tests=0;
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32})
    for(unsigned hole:{1u,4u,8u})for(bool timeouts:{false,true}){
      checkScheduledReference(mode,hole,37,timeouts);++tests;
    }
  std::printf("MFSK scheduled capture: %u exact queued ADC-scale reference texts, explicit skipped slots/ADC timeout, timing bounds and failure paths; grid=%zu B\n",tests,sizeof(CaptureGrid));
}

// A known missing grid position is not zero-valued ADC evidence. Use the
// independent measured Fldigi tone traces and retain the original time grid.
static void checkBoundedSampleGaps() {
  unsigned positive=0, dense16=0;
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
    const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
    const auto n=samplesPerSymbol(mode,rate);
    const char* trace=mode==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
    for(unsigned period:{2000u,4000u,8192u})
      for(unsigned offset:{0u,37u,119u})
        for(unsigned hole:{1u,4u,8u}) {
          TextSession session;assert(session.configure(mode,1500,rate));
          std::size_t pos=0;double phase=.45;
          for(unsigned sym=0;trace[sym];++sym) {
            unsigned tone=trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10;
            for(unsigned j=0;j<n;++j,++pos) {
              phase+=6.283185307179586*toneFrequency(mode,1500,tone)/rate;
              if(phase>=6.283185307179586)phase-=6.283185307179586;
              if((pos+offset)%period<hole)session.missingSamples(1);
              else session.push(int16_t(std::lround(11000*std::cos(phase))));
            }
          }
          // With whole-symbol erasure, every 0.5 s at 4 kHz is too dense
          // for the original MFSK16 quality gate. Do not loosen that gate
          // or call the negative result a successful decode.
          if(mode==Mode::Mfsk16&&period==2000) {
            assert(session.acquisitions()>0&&session.losses()>0);
            assert(session.output().size()==0);++dense16;
          } else {
            assert(session.acquisitions()==1&&session.losses()==0);
            assert(std::string(session.output().text()).find(mfsk_reference::kExpectedTail)!=std::string::npos);
            ++positive;
          }
        }
    // Every possible N-sample window contains at least one absent position:
    // neither coarse center nor symbol-phase hypothesis can use it.
    CenterSearch center;SymbolTiming timing;SymbolMetrics metrics;
    assert(center.configure(mode,1500,rate)&&timing.configure(mode,1500,rate,true,true));
    float hz=-123;double phase=.3;
    for(unsigned sym=0;sym<300;++sym) {
      const auto tone=unsigned(trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10);
      for(unsigned j=0;j<n;++j) {
        phase+=6.283185307179586*toneFrequency(mode,1500,tone)/rate;
        if(phase>=6.283185307179586)phase-=6.283185307179586;
        int16_t x=int16_t(std::lround(12000*std::cos(phase)));
        bool found=j==n/2?center.pushMissing(hz):center.push(x,hz);
        auto event=j==n/2?timing.pushMissing(metrics):timing.push(x,metrics);
        assert(!found&&hz==-123&&center.lastGridBins()==0&&event==TimingEvent::None);
      }
    }
    assert(!timing.acquired()&&timing.clockObservations()==0);
    // One missing sample after lock: the window containing it MUST be
    // erased, rather than producing valid tones or clock evidence.
    for(unsigned j=0;j<3;++j) {
      assert(timing.configure(mode,1500,rate,true,true));
      unsigned lock=0,erased=0,known=0;std::size_t lastMissing=0,lastEvent=0,pos=0;
      bool injected=false;
      for(unsigned sym=0;sym<240;++sym) {
        unsigned tone=trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10;
        for(unsigned k=0;k<n;++k,++pos) {
          phase+=6.283185307179586*toneFrequency(mode,1500,tone)/rate;
          if(phase>=6.283185307179586)phase-=6.283185307179586;
          const bool missing=lock&&!injected&&pos-lastEvent==n*(j+1)/4;
          if(missing){lastMissing=pos;injected=true;}
          const auto e=missing?timing.pushMissing(metrics):timing.push(int16_t(std::lround(12000*std::cos(phase))),metrics);
          if(e==TimingEvent::Acquired){++lock;lastEvent=pos;}
          if(e==TimingEvent::Symbol||e==TimingEvent::Erasure) {
            const bool incomplete=injected&&pos-lastMissing<n;
            if(incomplete) {
              assert(e==TimingEvent::Erasure&&!metrics.valid&&timing.clockObservations()==0);
              for(const auto q:metrics.soft)assert(q==0);
              ++erased;
            } else if(e==TimingEvent::Symbol)++known;
            lastEvent=pos;
          }
          assert(e!=TimingEvent::Lost);
        }
      }
      assert(lock==1&&injected&&erased>=1&&known>150);
    }
    // Sparse holes must not turn a single carrier, binary FSK or noise
    // into protocol evidence. Independent deterministic noise generator.
    for(unsigned kind=0;kind<3;++kind) {
      TextSession invalid;assert(invalid.configure(mode,1500,rate));
      uint32_t noise=0x5ca1ab1e;phase=.17;
      for(std::size_t i=0;i<420*n;++i) {
        noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
        unsigned tone=kind==1?(i/n)%2?3:12:5;
        phase+=6.283185307179586*toneFrequency(mode,1500,tone)/rate;
        if(phase>=6.283185307179586)phase-=6.283185307179586;
        int16_t x=kind==2?int16_t(int(noise%24001)-12000):int16_t(std::lround(12000*std::cos(phase)));
        if(i%2000<8)invalid.missingSamples(1);else invalid.push(x);
      }
      assert(invalid.acquisitions()==0&&invalid.output().size()==0);
    }
    TextSession boundary;
    assert(boundary.configure(mode,1500,rate));
    boundary.missingSamples(0);
    boundary.missingSamples(5);boundary.missingSamples(3);
    assert(boundary.losses()==0);
    boundary.missingSamples(1);assert(boundary.losses()==1);
    boundary.missingSamples(std::numeric_limits<unsigned>::max());assert(boundary.losses()==1);
    boundary.push(0);boundary.missingSamples(std::numeric_limits<unsigned>::max());
    assert(boundary.losses()==2&&boundary.state()==TextState::CenterSearch);
    boundary.stop();boundary.missingSamples(8);assert(boundary.state()==TextState::Idle&&boundary.losses()==2);
  }
  std::printf("MFSK bounded missing grid: %u exact reference tails, %u dense MFSK16 cases fail closed; incomplete center/timing windows, neutral erasures, 9 unrelated signals and bounded resets verified\n",positive,dense16);
}

// Independent masked-fit checks. The unobserved values contain deliberate
// hostile placeholders; changing them must leave the entire fit identical.
static void checkObservedFits() {
  unsigned positive=0,negative=0;
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64})for(uint32_t rate:{4000u,6000u}) {
    const auto n=samplesPerSymbol(mode,rate);
    const float center=mode==Mode::Mfsk64&&rate==4000?1200.0f:1500.0f;
    const unsigned limit=unsigned(std::min(std::size_t(8),n/16));
    const auto first=ObservedMask::kPositions-n; // exercise final mask bit
    int16_t x[384]{},other[384]{};
    for(unsigned tone=0;tone<16;++tone)for(unsigned phase=0;phase<4;++phase)for(unsigned placement=0;placement<3;++placement) {
      ObservedMask mask;
      for(std::size_t i=0;i<n;++i) {
        const bool observed=placement==0?i>=limit:placement==1?i<n-limit:i%unsigned(n/limit)!=0;
        mask.set(first+i,observed);
        const double f=toneFrequency(mode,center,tone)+(phase%2?.1:-.1)*toneSpacing(mode);
        x[i]=int16_t(std::lround(12000*std::cos(.42+phase*.75+6.283185307179586*f*i/rate)+300+int((i*37+tone)%401)-200));
        other[i]=x[i];
        if(!observed){x[i]=32767;other[i]=-32768;}
      }
      const auto a=fitObservedTone(mode,center,rate,x,n,mask,first);
      const auto b=fitObservedTone(mode,center,rate,other,n,mask,first);
      assert(a.valid&&a.bestTone==tone&&a.grayWord==grayDecode(uint8_t(tone))&&b.valid&&b.bestTone==a.bestTone);
      assert(a.peakFraction==b.peakFraction&&a.dominance==b.dominance);
      for(unsigned k=0;k<16;++k)assert(a.power[k]==b.power[k]);
      for(unsigned k=0;k<4;++k) {
        assert(a.soft[k]==b.soft[k]&&std::fabs(a.soft[k])<=.75f);
        assert((a.soft[k]>0)==bool(a.grayWord&(1u<<(3-k))));
      }
      ++positive;
    }
    for(unsigned kind=0;kind<6;++kind) {
      ObservedMask mask;uint32_t noise=0x5ca1ab1e;
      for(std::size_t i=0;i<n;++i) {
        mask.set(first+i,kind==0|| (kind!=1&&i>=(kind==2?limit+1:limit)));
        noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
        const double a=6.283185307179586*toneFrequency(mode,center,2)*i/rate;
        const double b=6.283185307179586*toneFrequency(mode,center,12)*i/rate;
        x[i]=kind==3?1234:kind==4?int16_t(int(noise%24001)-12000):
          kind==5?int16_t(std::lround(6000*std::cos(a)+6000*std::cos(b))):int16_t(std::lround(12000*std::cos(a)));
      }
      const auto m=fitObservedTone(mode,center,rate,x,n,mask,first);
      assert(!m.valid);for(auto q:m.soft)assert(q==0);++negative;
    }
    ObservedMask empty;assert(!fitObservedTone(mode,center,rate,x,n,empty,ObservedMask::kPositions-1).valid);
    assert(!fitObservedTone(mode,std::numeric_limits<float>::quiet_NaN(),rate,x,n,empty,first).valid);
  }
  std::printf("MFSK observed-only fit: %u exact tone/phase/mask cases with hostile missing values, %u rejection cases\n",positive,negative);
}

static void checkObservedReference(Mode mode,uint32_t rate,unsigned period,unsigned offset,unsigned hole,int ppm,float shift,bool noisy) {
  TextSession session;assert(session.configure(mode,1500,rate,true));
  const char* trace=mode==Mode::Mfsk64?mfsk_reference::kToneTrace64:mfsk_reference::kToneTrace16And32;
  const auto n=samplesPerSymbol(mode,rate);
  const double ratio=1.+ppm/1.e6,center=(1500.+shift*toneSpacing(mode))/ratio;
  std::size_t pos=0,previousEnd=0;double phase=.45;uint32_t noise=0x5ca1ab1e;
  for(unsigned sym=0;trace[sym];++sym) {
    unsigned tone=trace[sym]<='9'?trace[sym]-'0':trace[sym]-'a'+10;
    std::size_t end=std::lround((sym+1)*n*ratio),length=end-previousEnd;previousEnd=end;
    for(std::size_t j=0;j<length;++j,++pos) {
      phase+=6.283185307179586*(center+(double(tone)-7.5)*toneSpacing(mode)/ratio)/rate;
      if(phase>=6.283185307179586)phase-=6.283185307179586;
      noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;
      if((pos+offset)%period<hole)session.missingSamples(1);
      else session.push(int16_t(std::lround(11000*std::cos(phase)+(noisy?int(noise%1201)-600:0))));
    }
  }
  assert(session.acquisitions()==1&&session.losses()==0&&session.observedSymbols()>0);
  assert(std::string(session.output().text()).find(mfsk_reference::kExpectedTail)!=std::string::npos);
}

static void checkObservedStreams() {
  unsigned positives=0,negatives=0;
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32}) {
    for(unsigned period:{2000u,4000u,8192u})for(unsigned off:{0u,37u,119u})for(unsigned hole:{1u,4u,8u}) {
      checkObservedReference(mode,4000,period,off,hole,0,0,false);++positives;
    }
    for(int ppm:{-4000,-2000,0,2000,4000})for(float shift:{-1.37f,1.63f}) {
      checkObservedReference(mode,4000,2000,37,8,ppm,shift,true);++positives;
    }
    // Check an approved partial fit neither advances the tracked center
    // nor uses the missing window for a clock-transition observation.
    SymbolTiming timing;SymbolMetrics metrics;
    assert(timing.configure(mode,1500,4000,true,true,true));
    const auto symbolN=samplesPerSymbol(mode);
    const char* tr=mfsk_reference::kToneTrace16And32;
    unsigned acquired=0,partial=0;double angle=.45;std::size_t sampleIndex=0;
    for(unsigned sym=0;sym<300;++sym) {
      unsigned tone=tr[sym]<='9'?tr[sym]-'0':tr[sym]-'a'+10;
      for(unsigned j=0;j<symbolN;++j,++sampleIndex) {
        angle+=6.283185307179586*toneFrequency(mode,1500,tone)/4000;
        if(angle>=6.283185307179586)angle-=6.283185307179586;
        const float formerCenter=timing.centerHz();
        const auto e=sampleIndex%2000<8?timing.pushMissing(metrics):timing.push(int16_t(std::lround(12000*std::cos(angle))),metrics);
        if(e==TimingEvent::Acquired)++acquired;
        if(timing.lastObservedFit()) {
          assert(e==TimingEvent::Symbol&&metrics.valid&&timing.centerHz()==formerCenter&&timing.clockObservations()==0&&timing.clockAdjustment()==0);
          ++partial;
        }
        assert(e!=TimingEvent::Lost);
      }
    }
    assert(acquired==1&&partial>10);
    timing.reset();assert(!timing.lastObservedFit());
    // Real center/timing acquisition of non-MFSK-coded FSK must still
    // fail the existing FEC gate with optional partial-fit evidence.
    for(unsigned kind=0;kind<4;++kind) {
      TextSession invalid;assert(invalid.configure(mode,1500,4000,true));
      const auto n=samplesPerSymbol(mode);
      double phase=.45,phase2=.12;uint32_t random=0x5ca1ab1eU + kind;
      std::size_t pos=0;
      for(unsigned sym=0;sym<1000;++sym) {
        random^=random<<13;random^=random>>17;random^=random<<5;
        unsigned tone=random&15u,other=(tone+7)&15u;
        for(std::size_t j=0;j<n;++j,++pos) {
          phase+=6.283185307179586*toneFrequency(mode,1500,tone)/4000;
          phase2+=6.283185307179586*toneFrequency(mode,1500,other)/4000;
          if(phase>=6.283185307179586)phase-=6.283185307179586;
          if(phase2>=6.283185307179586)phase2-=6.283185307179586;
          if(pos%2000<8)invalid.missingSamples(1);
          else invalid.push(int16_t(std::lround(7500*std::cos(phase)+(kind==3?7500*std::cos(phase2):0))));
        }
      }
      if(kind<3)assert(invalid.acquisitions()>0&&invalid.observedSymbols()>0);
      assert(invalid.output().size()==0);++negatives;
    }
    // With missing positions in every candidate window, opt-in mode
    // cannot acquire (no fitting prior to an independently acquired phase).
    TextSession dense;assert(dense.configure(mode,1500,4000,true));
    const auto n=samplesPerSymbol(mode);
    double phase=.0;
    for(unsigned i=0;i<500*n;++i) {
      phase+=6.283185307179586*toneFrequency(mode,1500,(i/n)%16)/4000;
      if(phase>=6.283185307179586)phase-=6.283185307179586;
      if(i%n==n/2)dense.missingSamples(1);else dense.push(int16_t(std::lround(12000*std::cos(phase))));
    }
    assert(dense.acquisitions()==0&&dense.observedSymbols()==0&&dense.output().size()==0);
  }
  std::printf("MFSK observed-only streams: %u exact independent reference tails (including dense MFSK16 and +/-4000 ppm), %u unrelated FSK cases rejected; pre-lock incomplete windows still rejected\n",positives,negatives);
}

int main() {
  assert(quantizeSoft(1.0f)==127&&quantizeSoft(-1.0f)==-127);
  assert(quantizeSoft(0.0f)==0&&quantizeSoft(std::numeric_limits<float>::quiet_NaN())==0);
  checkBoundedSampleGaps();checkObservedFits();checkObservedStreams();
  checkRxGateAndAssembly(); checkRxRuntime(Mode::Mfsk16); checkRxRuntime(Mode::Mfsk32);
  checkRuntimeObservedStreams();
  checkScheduledCapture();
  std::printf("MFSK RX runtime: epoch/stop/restart, explicit sample-gap assembler, 2 exact queued reference texts\n");
  checkPcmQueue(); checkQueuedSession(Mode::Mfsk16); checkQueuedSession(Mode::Mfsk32);
  checkDelay(); checkFec(); checkVaricode(); checkQualityWindows(); {const auto saved=rng;checkTextOutput();rng=saved;}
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
  checkFldigiReference(Mode::Mfsk16,4000,0,0,true);
  checkFldigiReference(Mode::Mfsk32,4000,0,0,true);
  checkFldigiReference(Mode::Mfsk64,6000,0,0,true);
  for(unsigned trial=0;trial<4;++trial) {
    checkUnrelatedTones(Mode::Mfsk16,4000,trial);
    checkUnrelatedTones(Mode::Mfsk32,4000,trial);
    checkUnrelatedTones(Mode::Mfsk64,6000,trial);
  }
  for(auto a:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64})
    for(auto b:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64})if(a!=b)checkWrongMode(a,b,6000);
  for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
    const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
    checkTextSessionLifecycle(mode,rate);checkPictureSession(mode,rate);
  }
  std::printf("MFSK text session: 18 reference traces / 4032 tail octets, 18 unrelated/wrong-mode cases, 3 gap/stop and 3 picture pause/resume fixtures; state=%zu B\n",sizeof(TextSession));
  std::printf("MFSK qualified Fldigi reference: 18 traces, 4032 exact tail octets; 12 unrelated/competing-tone and 6 wrong-mode fixtures rejected\n");
  std::printf("MFSK soft-bit chain: 482 delay symbols, 4049 noisy FEC bits, 6 x 1024 audio-to-bit fixtures (3 modes, clean/4 symbol erasure); bitstream=%zu B\n",sizeof(Bitstream));
}
