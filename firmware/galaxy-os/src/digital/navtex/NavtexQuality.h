#pragma once
#include <cmath>
#include <stdint.h>

// Presentation telemetry only; no RF S-meter calibration or decoder decision thresholds.
namespace NavtexQuality {
enum class Reception:uint8_t { NoLock, TonePair, Synchronized };
inline uint8_t percent(float contrast) {
  if(!std::isfinite(contrast)||contrast<=1.0f)return 0;
  if(contrast>=100.0f)return 100;
  // 0..20 dB of *relative* weakest candidate spectral-bin power / estimated noise,
  // displayed as Q 0..100. This is neither calibrated RF SNR nor probability of decoded text.
  return static_cast<uint8_t>(50.0f*std::log10(contrast)+0.5f);
}
constexpr Reception reception(bool fresh,bool tonePair,bool sync) {
  return !fresh||!tonePair?Reception::NoLock:sync?Reception::Synchronized:Reception::TonePair;
}
constexpr uint16_t color(Reception s) {
  return s==Reception::Synchronized?0x07E0:s==Reception::TonePair?0xFFE0:0xF800;
}
constexpr int kMeterInnerWidth=230;
constexpr int filledPixels(uint8_t q) {
  return (kMeterInnerWidth*(q>100?100:q))/100;
}
// Only observes existing completed block sequence under the service mutex.
// A stalled task must not leave a live green indicator or quality value on screen.
class Freshness {
public:
  void reset(uint32_t current=0){seen_=current;last_=0;seenNew_=false;}
  bool observe(uint32_t blocks,uint32_t now){
    if(blocks!=seen_){seen_=blocks;last_=now;seenNew_=true;}
    return valid(now);
  }
  bool valid(uint32_t now) const {return seenNew_&&static_cast<uint32_t>(now-last_)<=500;}
private:
  uint32_t seen_=0,last_=0;
  bool seenNew_=false;
};
}
