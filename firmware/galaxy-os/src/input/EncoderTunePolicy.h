#pragma once
#include <stdint.h>

namespace EncoderTunePolicy {
// Reuse the established live-waterfall interval for normal manual
// tuning. It limits synchronous transactions, not encoder/display input.
constexpr uint32_t kMinIntervalMs=80;
constexpr uint32_t kPreviewSettleMs=2000;
class Cadence {
  uint32_t last_=0;
  bool valid_=false;
 public:
  bool quietFor(uint32_t now,uint32_t interval)const{
    return !valid_||uint32_t(now-last_)>=interval;
  }
  bool due(uint32_t now)const{return quietFor(now,kMinIntervalMs);}
  void completed(uint32_t now){last_=now;valid_=true;}
};
// Keep the pre-existing slower fallback when not on the normal radio
// screen; normal encoder menu/quick-menu clicks explicitly flush pending
// tuning before entering their overlays, unchanged.
inline bool shouldCommit(bool normal,int32_t pending,uint32_t now,
                         uint32_t lastChange,const Cadence& cadence){
  return pending!=0&&(normal?cadence.due(now):uint32_t(now-lastChange)>=kPreviewSettleMs);
}
}
