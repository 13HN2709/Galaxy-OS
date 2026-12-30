#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cmath>

// Host-qualification phase for a future optional RTTY AUTO mode.
// Observes demodulated soft polarity and actual ITA2 start/stop framing;
// does not emit letters, tune hardware, change the existing RTTY service, or score words.
namespace rttyAuto {
struct Profile { float baud;uint16_t shift;bool reverse; };
constexpr Profile kProfiles[]={
  {45.45f,170,false},{45.45f,170,true},{50.0f,450,false},{50.0f,450,true},
  {45.45f,450,false},{45.45f,450,true},{50.0f,170,false},{50.0f,170,true}
};
constexpr size_t kCount=sizeof(kProfiles)/sizeof(kProfiles[0]);

struct Evidence {
  uint32_t samples=0,lockedSamples=0;
  uint16_t attempted=0,valid=0,validEdges=0;
  uint32_t symbols=0;
  float edgeError=0;
  // Mean weaker/stronger candidate tone power from same observed audio window.
  float toneBalance=0;

  unsigned unique() const {
    unsigned n=0;uint32_t m=symbols;while(m){m&=m-1;++n;}return n;
  }
  float fraction() const{return attempted?static_cast<float>(valid)/attempted:0;}
  float meanError() const{return validEdges?edgeError/validEdges:1.0f;}
  bool eligible() const {
    return samples&&static_cast<float>(lockedSamples)/samples>=0.65f&&
      toneBalance>=0.12f&&valid>=12&&attempted>=valid&&fraction()>=0.85f&&unique()>=4&&validEdges>=20&&meanError()<=0.22f;
  }
  float score() const {
    return eligible()?0.45f*fraction()+0.35f*(1.0f-meanError()/0.30f)+0.20f*std::sqrt(toneBalance):0.0f;
  }
};

class FrameProbe {
public:
  void reset(float samplesPerBit){
    period_=samplesPerBit;ev_={};have_=last_=inFrame_=false;run_=age_=0;
    center_=code_=edges_=0;edgeError_=0;good_=true;
  }
  const Evidence& evidence() const{return ev_;}
  void push(bool mark,bool locked){
    ++ev_.samples;
    if(!locked){have_=inFrame_=false;run_=0;return;}
    ++ev_.lockedSamples;
    if(!have_){have_=true;last_=mark;run_=1;return;}
    const bool transition=mark!=last_;
    if(!inFrame_){
      if(last_&&!mark&&static_cast<float>(run_)>=0.65f*period_){
        inFrame_=true;age_=0;center_=code_=edges_=0;edgeError_=0;good_=true;
      }
    }else{
      ++age_;
      if(transition&&age_<=6.75f*period_){
        const float u=age_/period_;
        edgeError_+=std::fabs(u-std::floor(u+0.5f));
        ++edges_;
      }
      while(center_<8&&static_cast<float>(age_)>=period_*(center_==7?7.1f:static_cast<float>(center_)+0.5f)){
        if(center_==0){if(mark)good_=false;}
        else if(center_<=5){if(mark)code_|=static_cast<uint8_t>(1U<<(center_-1));}
        else if(!mark)good_=false;
        ++center_;
      }
      if(center_==8){
        if(ev_.attempted<65535)++ev_.attempted;
        if(good_&&edges_&&ev_.valid<65535){
          ++ev_.valid;ev_.symbols|=uint32_t{1}<<code_;
          if(ev_.validEdges<=65535-edges_){ev_.validEdges+=edges_;ev_.edgeError+=edgeError_;}
        }
        inFrame_=false;
      }
    }
    run_=transition?1:run_<65535?run_+1:run_;last_=mark;
  }
private:
  float period_=132.0f,edgeError_=0;
  Evidence ev_{};
  bool have_=false,last_=false,inFrame_=false,good_=true;
  uint16_t run_=0,age_=0;
  uint8_t center_=0,code_=0,edges_=0;
};

struct Decision{int index=-1;float score=0,runnerUp=0;};
inline Decision choose(const Evidence (&scores)[kCount]){
  Decision result{};
  int best=-1;float first=0,second=0;
  for(size_t i=0;i<kCount;++i){
    const float s=scores[i].score();
    if(s>first){second=first;first=s;best=static_cast<int>(i);}
    else if(s>second)second=s;
  }
  result.score=first;result.runnerUp=second;
  // No forced selection when timing/polarity/profile evidence is insufficient or tied.
  if(best>=0&&first>=0.70f&&first-second>=0.10f)result.index=best;
  return result;
}
}
