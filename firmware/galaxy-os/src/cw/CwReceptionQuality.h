#pragma once
#include <cmath>
#include <stddef.h>
#include <stdint.h>

// Observational display helpers only: CW has no CRC/word-validity proof.
namespace CwQuality {
enum class Reception:uint8_t{NoLock,Tone,Timing};
inline uint8_t percent(float contrast){
  if(!std::isfinite(contrast)||contrast<=1.0f)return 0;
  if(contrast>=100.0f)return 100;
  return static_cast<uint8_t>(50.0f*std::log10(contrast)+0.5f);
}
inline bool mixedTiming(const float* marks,size_t count,float dot){
  if(!marks||count<5||!std::isfinite(dot)||dot<=0)return false;
  size_t dits=0,dahs=0;
  for(size_t i=0;i<count;++i){
    const float ratio=marks[i]/dot;
    if(ratio>=0.65f&&ratio<=1.65f)++dits;
    else if(ratio>=2.2f&&ratio<=3.8f)++dahs;
  }
  // Conservative timing evidence; repeated single E/dits cannot turn this green.
  return dits>=2&&dahs>=1&&(dits+dahs)*5>=count*4;
}
constexpr Reception reception(bool fresh,bool tone,bool timing,bool recent){
  return !fresh||!tone?Reception::NoLock:timing&&recent?Reception::Timing:Reception::Tone;
}
constexpr uint16_t color(Reception s){
  return s==Reception::Timing?0x07E0:s==Reception::Tone?0xFFE0:0xF800;
}
inline uint16_t milliseconds(float ms){
  return std::isfinite(ms)&&ms>0&&ms<=9999?static_cast<uint16_t>(ms+0.5f):0;
}
class Freshness{
public:
  void reset(uint32_t blocks=0,uint32_t marks=0){
    blocks_=blocks;marks_=baseline_=marks;lastBlock_=lastMark_=0;newBlock_=newMark_=false;
  }
  void invalidate(){reset(blocks_,marks_);}
  void observe(uint32_t blocks,uint32_t marks,uint32_t now){
    if(blocks!=blocks_){blocks_=blocks;lastBlock_=now;newBlock_=true;}
    if(marks!=marks_){marks_=marks;lastMark_=now;newMark_=true;}
  }
  bool fresh(uint32_t now) const {return newBlock_&&static_cast<uint32_t>(now-lastBlock_)<=500;}
  bool recentTiming(uint32_t now) const{
    return fresh(now)&&newMark_&&static_cast<uint32_t>(marks_-baseline_)>=3&&static_cast<uint32_t>(now-lastMark_)<=2500;
  }
private:
  uint32_t blocks_=0,marks_=0,baseline_=0,lastBlock_=0,lastMark_=0;
  bool newBlock_=false,newMark_=false;
};
}
