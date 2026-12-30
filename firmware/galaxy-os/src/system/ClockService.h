#pragma once

#include <Arduino.h>
#include <time.h>

// The system epoch is always UTC. Timezone selection changes local presentation only.
#include "ClockZoneOptions.h"
#include "RdsUtcClock.h"
class ClockService {
public:
  void begin();
  void update(bool wifiConnected);

  // Called on the receiver loop, not from DSP or a FIFO interrupt.
  bool observeRds(const RdsUtcClock::Sample& sample,uint32_t frequency,uint32_t generation,uint16_t pi,bool allowed);
  bool rdsClockActive() const { return rdsClock_; }
  bool synchronized() const;
  time_t utcEpoch() const;
  bool getUtc(struct tm& out) const;
  bool getLocal(struct tm& out) const;
  bool utcToLocal(time_t utc, struct tm& out) const;
  bool localToUtc(const struct tm& local, time_t& utc) const;
  bool setUtcEpoch(time_t utc);
  bool setUtcEpochMillis(int64_t utcMs);
  int64_t utcEpochMillis() const;
  bool setLocalZoneCode(uint8_t code);
  uint8_t localZoneCode() const { return localZoneCode_; }

private:
  char localTimezone_[64] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
  uint8_t localZoneCode_ = ClockZoneOptions::kAutomatic;
  bool sntpStarted_ = false;
  bool lastSyncState_ = false;
  uint32_t lastStatusLogMs_ = 0;
  RdsUtcClock::Gate rdsGate_;
  bool rdsClock_=false;
  uint32_t lastRdsSetMs_=0;
};
