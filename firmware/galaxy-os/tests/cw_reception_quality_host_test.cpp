#include "../src/cw/CwReceptionQuality.h"
#include "../src/cw/NewCWDecoder.h"
#include <cassert>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
int main(){
  using namespace CwQuality;
  assert(percent(0)==0&&percent(1)==0&&percent(10)==50&&percent(100)==100);
  assert(percent(-1)==0&&percent(std::numeric_limits<float>::quiet_NaN())==0);
  uint8_t previous=0;
  for(unsigned i=1;i<=200;++i){const auto q=percent(static_cast<float>(i));assert(q>=previous&&q<=100);previous=q;}
  const float dots[]={80,81,79,80,82,80},mix[]={80,240,78,244,81,79},noise[]={18,300,55,480,80,19};
  assert(!mixedTiming(dots,6,80)&&mixedTiming(mix,6,80)&&!mixedTiming(noise,6,80));
  assert(!mixedTiming(mix,4,80)&&!mixedTiming(nullptr,6,80)&&!mixedTiming(mix,6,0));
  assert(reception(true,true,false,true)==Reception::Tone);
  assert(reception(true,true,true,true)==Reception::Timing);
  assert(reception(true,true,true,false)==Reception::Tone);
  assert(reception(false,true,true,true)==Reception::NoLock&&reception(true,false,true,true)==Reception::NoLock);
  assert(milliseconds(80.4f)==80&&milliseconds(240.6f)==241&&milliseconds(10000)==0);
  Freshness t;assert(!t.fresh(0));t.observe(1,1,100);assert(t.fresh(100)&&!t.recentTiming(100));
  t.observe(2,3,200);assert(t.recentTiming(200));assert(!t.fresh(701));
  t.invalidate();assert(!t.fresh(201));t.observe(3,4,300);assert(!t.recentTiming(300));
  t.observe(4,6,400);assert(t.recentTiming(400));t.observe(5,6,3000);assert(t.fresh(3000)&&!t.recentTiming(3000));
  t.reset(UINT32_MAX-1,UINT32_MAX-1);t.observe(UINT32_MAX,UINT32_MAX,UINT32_MAX-200U);t.observe(0,1,100);assert(t.fresh(100)&&t.recentTiming(100));
  cw::Decoder d;d.reset();assert(!d.locked()&&d.toneContrast()==0&&d.markSequence()==0);
  std::array<int16_t,12000> samples{};d.process(samples.data(),samples.size());assert(!d.locked()&&d.toneContrast()==0);
  constexpr double pi=3.14159265358979323846;
  for(size_t i=0;i<samples.size();++i)samples[i]=static_cast<int16_t>(1200.0*std::sin(2*pi*700*i/cw::SAMPLE_RATE));
  d.process(samples.data(),samples.size());assert(d.locked()&&std::fabs(d.pitchHz()-700.0f)<25.0f&&percent(d.toneContrast())>0);
  assert(!d.mixedTimingEvidence()); // a single sustained carrier is not valid Morse timing.
  d.reset();assert(!d.locked()&&d.toneContrast()==0&&d.lastMarkMs()==0&&d.lastGapMs()==0);
  std::puts("CW display: actual pitch/relative quality, mixed timing vs repeated dits, fresh mark/retune/wrap verified.");
}
