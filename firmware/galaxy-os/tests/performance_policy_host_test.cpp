#include <cassert>
#include <cstdio>
#include "../src/system/PerformanceManager.h"

int main(){
  PerformanceManager p;
  p.begin();
  assert(getCpuFrequencyMhz()==80&&p.fastWaterfallClock()==80);
  p.setFastWaterfallNetworkActive(true);
  assert(getCpuFrequencyMhz()==80); // no boost outside live layout
  p.setFastWaterfallActive(true);
  assert(getCpuFrequencyMhz()==160&&p.fastWaterfallClock()==80);
  auto changes=hostCpuChanges;
  p.setFastWaterfallNetworkActive(true);
  p.setFastWaterfallActive(true);
  assert(hostCpuChanges==changes);
  p.setFastWaterfallNetworkActive(false);
  assert(getCpuFrequencyMhz()==80);
  assert(p.setFastWaterfallClock(240));
  p.setFastWaterfallNetworkActive(true);
  assert(getCpuFrequencyMhz()==240);
  assert(p.setFastWaterfallClock(160)&&getCpuFrequencyMhz()==160);
  assert(p.setFastWaterfallClock(80)&&getCpuFrequencyMhz()==160);
  assert(!p.setFastWaterfallClock(100)&&p.fastWaterfallClock()==80);
  p.setFastWaterfallActive(false);
  assert(getCpuFrequencyMhz()==80);
  assert(p.setProfile(CpuProfile::FixedHigh)&&getCpuFrequencyMhz()==240);
  p.setFastWaterfallActive(true);
  assert(getCpuFrequencyMhz()==160);
  p.setFastWaterfallNetworkActive(false);
  assert(getCpuFrequencyMhz()==80);
  p.setFastWaterfallActive(false);
  assert(getCpuFrequencyMhz()==240);
  p.setProfile(CpuProfile::Auto);
  p.setWaterfallActive(true);
  assert(getCpuFrequencyMhz()==160);
  p.setFastWaterfallNetworkActive(true);
  assert(getCpuFrequencyMhz()==160);
  p.setWaterfallActive(false);
  assert(getCpuFrequencyMhz()==80);
  p.request(PerformanceReason::RadioDns,100);
  assert(getCpuFrequencyMhz()==240);
  hostMillis=101;p.update();
  assert(getCpuFrequencyMhz()==80);
  std::puts("Performance policy: offline 80 / WLAN minimum 160 / selected 240 / restore verified");
}
