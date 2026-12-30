#pragma once
#include <stdint.h>

// CW exposes the four useful narrow SSB choices from the existing tuner.
// The wider main-radio choices can be inherited and displayed but not selected.
namespace CwBandwidth {
constexpr uint8_t kSelectable=4,kHardwareCount=6;
inline const char* label(uint8_t choice){
  static const char* const labels[kHardwareCount]={"0.5 kHz","1.0 kHz","1.2 kHz","2.2 kHz","3.0 kHz","4.0 kHz"};
  return choice<kHardwareCount?labels[choice]:"--";
}
constexpr uint8_t next(uint8_t current,int16_t delta){
  if(!delta)return current;
  if(current>=kSelectable)return kSelectable-1; // first turn from inherited wide filter
  const int32_t n=static_cast<int32_t>(current)+delta;
  return n<0?0:n>=kSelectable?kSelectable-1:static_cast<uint8_t>(n);
}
enum class Result:uint8_t{Unchanged,Applied,Failed,RequiresSsb};

// Keep the manual filter override local to this decoder. A committed radio
// preset starts a new baseline; preview/cancel keeps the original baseline.
class Session {
public:
  void begin(uint8_t choice){baseline_=choice;changed_=false;}
  template<class Radio> Result edit(Radio& radio,bool ssb,int16_t delta){
    if(!ssb)return Result::RequiresSsb;
    const auto current=radio.ssbBandwidthChoice(),wanted=next(current,delta);
    if(wanted==current)return Result::Unchanged;
    if(wanted>=kSelectable||!radio.setBandwidthChoice(wanted))return Result::Failed;
    changed_=wanted!=baseline_;
    return Result::Applied;
  }
  template<class Radio> bool restore(Radio& radio,bool ssb){
    if(!changed_)return true;
    if(baseline_>=kHardwareCount||!radio.isReady())return false;
    if(radio.ssbBandwidthChoice()!=baseline_){
      if(!(ssb?radio.setBandwidthChoice(baseline_):radio.setSsbBandwidthChoice(baseline_)))return false;
    }
    changed_=false;return true;
  }
private:
  uint8_t baseline_=0;
  bool changed_=false;
};
}
