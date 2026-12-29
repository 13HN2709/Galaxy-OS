#include "../src/digital/mfsk/MfskToneBank.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <array>
#include <algorithm>
#include <limits>

using namespace mfsk;
constexpr float kCenter=1500.0f;
constexpr double pi=3.1415926535897932384626433832795;
static int16_t clip(double v) {
  return static_cast<int16_t>(std::lround(std::max(-32768.0,std::min(32767.0,v))));
}
static double hzFor(Mode mode,int tone,double center) {
  const double baud=mode==Mode::Mfsk16?15.625:mode==Mode::Mfsk32?31.25:62.5;
  return center+(tone-7.5)*baud;
}
// Independent signal generator: direct sin(), not the detector recurrence.
static void signal(std::array<int16_t,384>& s,Mode mode,int tone,double center,
                   double offset,double phase,double amplitude,double dc,double noise,
                   uint32_t seed=0x5a5a1234u, uint32_t sampleHz=4000) {
  const auto n=samplesPerSymbol(mode,sampleHz);
  for(size_t i=0;i<n;++i) {
    seed=1664525u*seed+1013904223u;
    const double r=double(seed>>8)/16777216.0*2.0-1.0;
    s[i]=clip(dc+amplitude*std::sin(2*pi*(hzFor(mode,tone,center)+offset)*i/double(sampleHz)+phase)+noise*r);
  }
}
static void checkWord(const SymbolMetrics& m,uint8_t tone,uint8_t word) {
  assert(m.valid && m.bestTone==tone && m.grayWord==word);
  for(size_t i=0;i<kBits;++i) assert((m.soft[i]>0.0f)==bool(word&(1u<<(3u-i))));
}
// The transmitted binary label -> Gray-coded tone mapping is calculated
// independently from the reference protocol: g = value XOR (value >> 1).
int main() {
  ToneBank bank;
  std::array<int16_t,384> data{};
  assert(!bank.analyse(data.data(),128).valid);
  assert(!bank.configure(static_cast<Mode>(255),kCenter));
  assert(!bank.configure(Mode::Mfsk32,200));
  assert(!bank.configure(Mode::Mfsk64,1800));
  assert(!bank.configure(Mode::Mfsk64,kCenter)); // 4 kHz leaves too little Nyquist guard
  assert(!bank.configure(Mode::Mfsk32,kCenter,4800));
  assert(!bank.configure(Mode::Mfsk32,std::numeric_limits<float>::quiet_NaN()));
  assert(samplesPerSymbol(Mode::Mfsk16)==256 && samplesPerSymbol(Mode::Mfsk32)==128 && samplesPerSymbol(Mode::Mfsk64)==64);
  assert(toneSpacing(Mode::Mfsk32)==31.25f);
  size_t exact=0,offset=0;
  for(Mode mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
    const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
    assert(bank.configure(mode,kCenter,rate));
    const auto n=bank.symbolSamples();
    for(unsigned word=0;word<16;++word) {
      const auto tone=static_cast<uint8_t>(word^(word>>1));
      for(double phase:{0.0,0.7,1.9,3.8}) {
        signal(data,mode,tone,kCenter,0,phase,1200,2048,0,0x5a5a1234u,rate);
        const auto m=bank.analyse(data.data(),n);
        checkWord(m,tone,static_cast<uint8_t>(word));
        assert(m.dominant);
        ++exact;
        // +/- 12% of the tone spacing; phase, DC and bounded noise varied.
        for(int sign:{-1,1}) {
          signal(data,mode,tone,kCenter,sign*toneSpacing(mode)*0.12,phase,900,1700,600,0x2353u+word,rate);
          const auto noisy=bank.analyse(data.data(),n);
          checkWord(noisy,tone,static_cast<uint8_t>(word));
          assert(noisy.dominant);
          ++offset;
        }
      }
    }
    data.fill(2048);
    assert(!bank.analyse(data.data(),n).valid);
    assert(!bank.analyse(nullptr,n).valid);
    assert(!bank.analyse(data.data(),n-1).valid);
    // Two equal-amplitude orthogonal tones: symbol is ambiguous, not dominant.
    for(size_t i=0;i<n;++i) data[i]=clip(900*std::sin(2*pi*hzFor(mode,2,kCenter)*i/double(rate))+900*std::sin(2*pi*hzFor(mode,10,kCenter)*i/double(rate)+0.5));
    const auto two=bank.analyse(data.data(),n);
    assert(two.valid && !two.dominant);
  }
  assert(bank.configure(Mode::Mfsk32,1300));
  signal(data,Mode::Mfsk32,10,1300,0,0.6,1000,2048,0);
  assert(bank.analyse(data.data(),128).bestTone==10);
  assert(!bank.configure(Mode::Mfsk32,1950));
  assert(!bank.analyse(data.data(),128).valid); // rejected configuration inert
  static_assert(sizeof(ToneBank)<=96,"fixed small tone bank");
  std::printf("MFSK16/32/64 symbol metrics: %zu exact + %zu noise/offset vectors; bank=%zu bytes\n",exact,offset,sizeof(ToneBank));
}
