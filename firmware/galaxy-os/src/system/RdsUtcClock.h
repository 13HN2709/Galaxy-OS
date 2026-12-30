#pragma once
#include <stdint.h>

// Layout-independent RDS 4A Clock-Time fallback. CT carries UTC date/minute
// and a separate local offset. The observed minute edge, not the display
// time or cached PS/RT snapshot, is the synchronization candidate.
namespace RdsUtcClock {
constexpr int64_t kMinEpoch=1704067200LL; // 2024-01-01 UTC
constexpr int64_t kMaxEpoch=4102444800LL; // 2100-01-01 UTC (exclusive)
constexpr uint32_t kMaxPollGapMs=500;
constexpr uint32_t kMaxAgeMs=500;
constexpr uint32_t kMinIntervalMs=59000;
constexpr uint32_t kMaxIntervalMs=61000;
constexpr uint32_t kRefreshMs=300000;

inline bool decode(uint16_t b,uint16_t c,uint16_t d,int64_t& utcSeconds){
  if((b>>11)!=8u)return false; // group 4, version A
  const uint32_t mjd=(static_cast<uint32_t>(b&3u)<<15)|(c>>1);
  const uint32_t hour=((c&1u)<<4)|(d>>12);
  const uint32_t minute=(d>>6)&63u;
  if(hour>=24||minute>=60||(d&31u)>24u)return false;
  const int64_t epoch=(static_cast<int64_t>(mjd)-40587LL)*86400LL+hour*3600LL+minute*60LL;
  if(epoch<kMinEpoch||epoch>=kMaxEpoch)return false;
  utcSeconds=epoch; // UTC: do not apply the transmitted local offset.
  return true;
}

struct Sample {
  int64_t utcSeconds=0;
  uint32_t receivedMs=0;
  uint16_t pi=0;
  bool valid()const{return pi!=0&&utcSeconds>=kMinEpoch&&utcSeconds<kMaxEpoch&&utcSeconds%60==0;}
};

class Gate {
public:
  void reset(){previous_={};frequency_=generation_=0;pi_=0;}
  // Every loop, even if no sample. Tuning, changed PI, or a busy receiver
  // invalidates an incomplete pair. Repeated snapshots/duplicate CT never
  // become a second observation. millis() subtraction tolerates rollover.
  bool observe(const Sample& s,uint32_t now,uint32_t frequency,uint32_t generation,
               uint16_t pi,bool allowed,int64_t& utcMs){
    if(!allowed||!frequency||!pi){reset();return false;}
    if(frequency_!=frequency||generation_!=generation||pi_!=pi){
      reset();frequency_=frequency;generation_=generation;pi_=pi;
    }
    if(!s.valid())return false;
    const uint32_t age=now-s.receivedMs;
    if(s.pi!=pi||age>kMaxAgeMs){previous_={};return false;}
    if(previous_.valid()&&s.utcSeconds==previous_.utcSeconds)return false;
    const uint32_t elapsed=s.receivedMs-previous_.receivedMs;
    const bool consecutive=previous_.valid()&&s.utcSeconds==previous_.utcSeconds+60&&
                           elapsed>=kMinIntervalMs&&elapsed<=kMaxIntervalMs;
    previous_=s;
    if(!consecutive)return false;
    // The SI4735 FIFO delay is not exactly known; only compensate for
    // measured processing time after the actual group read.
    utcMs=s.utcSeconds*1000LL+age;
    return true;
  }
private:
  Sample previous_{};
  uint32_t frequency_=0,generation_=0;
  uint16_t pi_=0;
};

// A valid manual/NTP clock wins. RDS-only refreshes are deliberately small,
// at least five minutes apart. Never leap to a different broadcaster's
// date/time after acquiring UTC; the user can choose the normal manual setter.
inline bool maySet(bool alreadyValid,bool rdsOwned,bool networkActive,
                   uint32_t sinceSetMs,int64_t currentMs,int64_t proposedMs){
  if(networkActive)return false;
  if(!alreadyValid)return true;
  if(!rdsOwned||sinceSetMs<kRefreshMs)return false;
  const int64_t delta=proposedMs-currentMs;
  return (delta>=250&&delta<=2000)||(delta<=-250&&delta>=-2000);
}
}
