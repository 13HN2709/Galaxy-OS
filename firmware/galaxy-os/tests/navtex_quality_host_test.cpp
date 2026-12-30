#include "../src/digital/navtex/NavtexQuality.h"
#include "../src/digital/rtty/RttyDecoder.h"
#include <cassert>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

int main(){
  using namespace NavtexQuality;
  assert(percent(-1)==0&&percent(0)==0&&percent(1)==0);
  assert(percent(std::numeric_limits<float>::quiet_NaN())==0);
  assert(percent(std::numeric_limits<float>::infinity())==0);
  assert(percent(10)==50&&percent(100)==100&&percent(1000)==100);
  uint8_t old=0;
  for(unsigned i=1;i<=200;++i){const auto q=percent(static_cast<float>(i));assert(q>=old&&q<=100);old=q;}
  assert(filledPixels(0)==0&&filledPixels(50)==115&&filledPixels(100)==230&&filledPixels(255)==230);
  for(unsigned f=0;f<2;++f)for(unsigned l=0;l<2;++l)for(unsigned s=0;s<2;++s){
    const auto r=reception(f!=0,l!=0,s!=0);
    assert(r==(!f||!l?Reception::NoLock:s?Reception::Synchronized:Reception::TonePair));
  }
  assert(color(Reception::NoLock)==0xF800&&color(Reception::TonePair)==0xFFE0&&color(Reception::Synchronized)==0x07E0);
  Freshness fresh;
  assert(!fresh.observe(0,100));
  assert(fresh.observe(1,110));
  assert(fresh.observe(1,610));
  assert(!fresh.observe(1,611));
  assert(fresh.observe(2,620));
  fresh.reset(2);
  assert(!fresh.observe(2,630));
  assert(fresh.observe(3,UINT32_MAX-200U));
  assert(fresh.observe(3,100));
  assert(!fresh.observe(3,301));
  // Existing tone search: a synthetic tone pair is *not proof of SITOR-B*,
  // but must provide real relative contrast; no new lock/framing decisions.
  rtty::Decoder demod;
  demod.configure(60,915.0f,700.0f,1300.0f,170);
  demod.reset();
  assert(demod.toneContrast()==0&&!demod.locked());
  std::array<int16_t,12000> samples{};
  demod.process(samples.data(),samples.size());
  assert(demod.toneContrast()==0&&!demod.locked());
  constexpr double pi=3.14159265358979323846;
  for(size_t i=0;i<samples.size();++i){
    const double t=static_cast<double>(i)/rtty::SAMPLE_RATE;
    samples[i]=static_cast<int16_t>(700.0*std::sin(2*pi*915*t)+700.0*std::sin(2*pi*1085*t));
  }
  demod.process(samples.data(),samples.size());
  assert(demod.locked()&&demod.toneContrast()>=3.0f&&percent(demod.toneContrast())>0);
  assert(reception(true,demod.locked(),false)==Reception::TonePair);
  demod.reset();
  assert(demod.toneContrast()==0&&!demod.locked());
  std::puts("NAVTEX display: relative tone contrast, no-lock/tone/sync LED, bounds and stale/wrap handling verified.");
}
