#include "ClockService.h"

#include <sys/time.h>
#include <esp_sntp.h>
#include <stdlib.h>

namespace {
constexpr char kNtpServer1[] = "pool.ntp.org";
constexpr char kNtpServer2[] = "time.google.com";
constexpr char kNtpServer3[] = "time.cloudflare.com";
constexpr time_t kValidEpochFloor = 1700000000; // Reject an unset/default system clock.
}

void ClockService::begin() {
  // Keep the system epoch in UTC; localtime_r/mktime apply the timezone.
  setLocalZoneCode(ClockZoneOptions::kAutomatic);
  sntpStarted_ = false;
  rdsClock_=false;rdsGate_.reset();lastRdsSetMs_=0;
  lastSyncState_ = synchronized();
  Serial.println("[CLOCK] UTC system time; Europe/Berlin local time with automatic CET/CEST");
}

void ClockService::update(bool wifiConnected) {
  // Once network time can take over, never discipline that clock from RDS.
  if(wifiConnected){rdsClock_=false;rdsGate_.reset();}
  if (wifiConnected && !sntpStarted_) {
    // SNTP runs asynchronously and disciplines the system UTC clock.
    configTzTime(localTimezone_, kNtpServer1, kNtpServer2, kNtpServer3);
    // Match the reference firmware's five-minute refresh cadence.
    esp_sntp_set_sync_interval(5UL * 60UL * 1000UL);
    const bool restarted = esp_sntp_restart();
    sntpStarted_ = true;
    Serial.printf("[CLOCK] SNTP started; five-minute sync interval applied=%s; waiting for UTC synchronization\\n",
      restarted ? "yes" : "no");
  } else if (!wifiConnected && sntpStarted_) {
    // Do not leave the SNTP client active after Wi-Fi is suspended or lost.
    esp_sntp_stop();
    sntpStarted_ = false;
    Serial.println("[CLOCK] SNTP stopped while Wi-Fi is unavailable");
  }

  const bool synced = synchronized();
  if (synced != lastSyncState_) {
    lastSyncState_ = synced;
    Serial.printf("[CLOCK] UTC synchronization %s\n", synced ? "available" : "unavailable");
  }

  const uint32_t now = millis();
  if (wifiConnected && !synced && now - lastStatusLogMs_ >= 30000) {
    lastStatusLogMs_ = now;
    Serial.println("[CLOCK] waiting for NTP time");
  }
}

bool ClockService::observeRds(const RdsUtcClock::Sample& sample,uint32_t frequency,uint32_t generation,uint16_t pi,bool allowed) {
  const uint32_t now=millis();
  const bool wasValid=synchronized();
  int64_t proposed=0;
  if(!rdsGate_.observe(sample,now,frequency,generation,pi,
      allowed&&!sntpStarted_&&(!wasValid||rdsClock_),proposed))return false;
  if(!RdsUtcClock::maySet(wasValid,rdsClock_,sntpStarted_,now-lastRdsSetMs_,utcEpochMillis(),proposed))return false;
  if(!setUtcEpochMillis(proposed))return false;
  rdsClock_=true;lastRdsSetMs_=now;
  Serial.printf("[CLOCK] RDS UTC %s PI=%04X freq=%lu kHz epoch_ms=%lld\n",
    wasValid?"refreshed":"acquired",unsigned(pi),static_cast<unsigned long>(frequency),static_cast<long long>(proposed));
  return !wasValid;
}

bool ClockService::setLocalZoneCode(uint8_t code) {
  char next[64];
  // POSIX TZ signs are opposite to the user-facing UTC offset. The pure
  // formatter includes quarter-hour zones and never changes the epoch.
  if(!ClockZoneOptions::formatPosix(code,next,sizeof(next))) return false;
  if(setenv("TZ",next,1)!=0) return false;
  tzset();
  snprintf(localTimezone_,sizeof(localTimezone_),"%s",next);
  localZoneCode_=code;
  Serial.printf("[CLOCK] Local timezone updated: %s; UTC epoch unchanged\n",localTimezone_);
  return true;
}

bool ClockService::synchronized() const {
  return time(nullptr) >= kValidEpochFloor;
}

time_t ClockService::utcEpoch() const {
  return synchronized() ? time(nullptr) : 0;
}

bool ClockService::getUtc(struct tm& out) const {
  const time_t now = utcEpoch();
  return now && gmtime_r(&now, &out) != nullptr;
}

bool ClockService::getLocal(struct tm& out) const {
  const time_t now = utcEpoch();
  return now && localtime_r(&now, &out) != nullptr;
}

bool ClockService::utcToLocal(time_t utc, struct tm& out) const {
  return utc >= kValidEpochFloor && localtime_r(&utc, &out) != nullptr;
}

bool ClockService::localToUtc(const struct tm& local, time_t& utc) const {
  struct tm fields = local;
  fields.tm_isdst = -1; // Resolve daylight saving from the selected local timezone.
  const time_t converted = mktime(&fields);
  if (converted < kValidEpochFloor) return false;
  utc = converted;
  return true;
}

bool ClockService::setUtcEpoch(time_t utc) {
  if (utc < kValidEpochFloor) return false;
  timeval value{};
  value.tv_sec = utc;
  value.tv_usec = 0;
  if(settimeofday(&value,nullptr)!=0)return false;
  rdsClock_=false;rdsGate_.reset();return true;
}

// Used by the confirmed local/app setter and the guarded RDS UTC fallback.
// Calls must occur outside active decoder windows.
bool ClockService::setUtcEpochMillis(int64_t utcMs) {
  if(utcMs<1700000000000LL||utcMs>=4102444800000LL)return false;
  timeval value{};
  value.tv_sec=static_cast<time_t>(utcMs/1000LL);
  value.tv_usec=static_cast<suseconds_t>((utcMs%1000LL)*1000LL);
  if(settimeofday(&value,nullptr)!=0)return false;
  rdsClock_=false;rdsGate_.reset();return true;
}
int64_t ClockService::utcEpochMillis() const {
  if(!synchronized())return 0;
  timeval value{};
  if(gettimeofday(&value,nullptr)!=0)return 0;
  return static_cast<int64_t>(value.tv_sec)*1000LL+value.tv_usec/1000;
}
