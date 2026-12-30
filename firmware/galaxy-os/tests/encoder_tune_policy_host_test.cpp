#include "../src/input/EncoderTunePolicy.h"
#include <cassert>
#include <cstdint>
#include <cstdio>

int main(){
  using namespace EncoderTunePolicy;
  static_assert(kMinIntervalMs==80&&kPreviewSettleMs==2000,"independent timings");
  Cadence cadence;
  assert(shouldCommit(true,1,100,100,cadence));  // first detent immediately
  assert(!shouldCommit(true,0,100,100,cadence)); // zero accumulated delta
  cadence.completed(100);                      // actual synchronous completion
  assert(!shouldCommit(true,2,179,179,cadence));
  assert(shouldCommit(true,2,180,180,cadence));  // doesn't wait for rotation to stop
  assert(!shouldCommit(false,2,2099,100,cadence));
  assert(shouldCommit(false,2,2100,100,cadence));
  assert(!shouldCommit(false,0,3000,100,cadence));
  assert(!cadence.quietFor(124,25)&&cadence.quietFor(125,25));
  // Continuous high-rate rotation: allow one combined tune per interval,
  // no lost delta, no replay after pending work is committed.
  Cadence rapid; int32_t pending=0,applied=0; unsigned commits=0;
  for(uint32_t t=0;t<=1000;++t){
    if(t%5==0)++pending;
    if(shouldCommit(true,pending,t,t,rapid)){
      applied+=pending;pending=0;++commits;rapid.completed(t);
    }
  }
  assert(commits==13&&applied+pending==201&&pending>0);
  assert(shouldCommit(true,pending,1040,1000,rapid));
  applied+=pending;pending=0;rapid.completed(1040);
  assert(applied==201&&!shouldCommit(true,pending,1120,1000,rapid));
  // Wrap-safe timer, including completion at millis()==0.
  Cadence rollover;rollover.completed(UINT32_MAX-39);
  assert(!rollover.due(39)&&rollover.due(40));
  rollover.completed(0);assert(!rollover.due(79)&&rollover.due(80));
  assert(!shouldCommit(false,1,0,UINT32_MAX-100,rollover));
  assert(shouldCommit(false,1,1900,UINT32_MAX-100,rollover));
  Cadence reversal;reversal.completed(10);
  assert(!shouldCommit(true,-3,89,80,reversal)&&shouldCommit(true,-3,90,90,reversal));
  puts("Encoder tune policy: immediate first step, bounded continuous rotation, zero/reversal, preview and timer wrap passed");
}
