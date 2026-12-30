#include "../src/digital/rtty/RttyReceptionQuality.h"
#include "../src/digital/rtty/RttyDecoder.h"
#include <cassert>
#include <array>
#include <cstdio>
int main(){
  using namespace RttyQuality;
  assert(percent(0)==0&&percent(10)==50&&percent(100)==100);
  assert(reception(false,true,true)==Reception::NoLock);
  assert(reception(true,true,false)==Reception::Tone&&reception(true,true,true)==Reception::Framing);
  Freshness t;assert(!t.fresh(0));t.observe(1,1,100);assert(t.fresh(100)&&!t.framing(100,1));
  t.observe(2,4,200);assert(t.framing(200,4));assert(!t.framing(701,4));t.reset(2,4);assert(!t.framing(701,4));
  t.observe(3,5,UINT32_MAX-200U);t.observe(4,5,100);assert(t.framing(100,4));t.observe(5,5,1400);assert(!t.framing(1400,4));


  rtty::Decoder d;d.reset();
  assert(d.validFrames()==0&&d.framingStreak()==0&&d.toneBalance()==0);
  std::array<int16_t,6000> silence{};
  d.process(silence.data(),silence.size());
  assert(!d.locked()&&d.validFrames()==0&&d.framingStreak()==0);
  std::puts("RTTY display: quality bounds, frame streak vs tone lock, stale/wrap handling verified.");
}
