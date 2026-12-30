#pragma once
#include <cmath>
#include <stdint.h>
namespace RttyQuality {
enum class Reception:uint8_t{NoLock,Tone,Framing};
inline uint8_t percent(float contrast){
  if(!std::isfinite(contrast)||contrast<=1.0f)return 0;
  if(contrast>=100.0f)return 100;
  return static_cast<uint8_t>(50.0f*std::log10(contrast)+0.5f);
}
constexpr Reception reception(bool fresh,bool tone,bool framed){
  return !fresh||!tone?Reception::NoLock:framed?Reception::Framing:Reception::Tone;
}
constexpr uint16_t color(Reception s){return s==Reception::Framing?0x07E0:s==Reception::Tone?0xFFE0:0xF800;}
class Freshness {
public:
  void reset(uint32_t blocks=0,uint32_t frames=0){blocks_=blocks;frames_=frames;lastBlock_=lastFrame_=0;newBlock_=newFrame_=false;}
  void observe(uint32_t blocks,uint32_t frames,uint32_t now){
    if(blocks!=blocks_){blocks_=blocks;lastBlock_=now;newBlock_=true;}
    if(frames!=frames_){frames_=frames;lastFrame_=now;newFrame_=true;}
  }
  bool fresh(uint32_t now) const {return newBlock_&&static_cast<uint32_t>(now-lastBlock_)<=500;}
  bool framing(uint32_t now,uint8_t streak)const{return fresh(now)&&newFrame_&&streak>=4&&static_cast<uint32_t>(now-lastFrame_)<=1500;}
private:
  uint32_t blocks_=0,frames_=0,lastBlock_=0,lastFrame_=0;bool newBlock_=false,newFrame_=false;
};
}
