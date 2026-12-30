#pragma once
#include "RttyAutoProfile.h"

// Pure control model for a future opt-in device service. One demodulator
// at a time; each shift/baud pair shares its soft bits between two polarities.
// No PCM buffer, spectrum allocation, tuner/BFO or decoder changes here.
namespace rttyAuto {
constexpr uint32_t kWindowSamples=48000; // 8 s at the existing 6000 Hz
constexpr size_t kPairs=kCount/2;
struct WindowResult {Evidence normal{},reverse{};bool complete=false;};

class WindowProbe {
public:
  void reset(float samplesPerBit){
    normal_.reset(samplesPerBit);reverse_.reset(samplesPerBit);
    balances_=0;balancedBlocks_=0;invalid_=false;
  }
  void push(float markSoft,bool locked){
    if(ready())return;
    normal_.push(markSoft>0,locked);reverse_.push(markSoft<0,locked);
  }
  void observeBalance(float balance,bool locked){
    if(locked&&std::isfinite(balance)&&balance>=0&&balance<=1){
      balances_+=balance;++balancedBlocks_;
    }
  }
  // Instrument capture discontinuities in the future service; don't classify
  // a window across a retune, missed block, or other unknown gap.
  void invalidate(){invalid_=true;}
  uint32_t samples()const{return normal_.evidence().samples;}
  bool ready()const{return samples()==kWindowSamples;}
  // The caller knows exactly how many samples were skipped by a brief mutex miss.
  // Mark the time as unlocked evidence, never feed fabricated PCM to the demodulator.
  // Longer/unknown gaps instead invalidate the independent sweep.
  void missing(uint32_t count){
    if(count>60){invalidate();return;}
    while(count&&!ready()){--count;push(0.0f,false);}
  }
  WindowResult result()const{
    WindowResult out{};out.complete=ready()&&!invalid_;
    if(!out.complete)return out;
    out.normal=normal_.evidence();out.reverse=reverse_.evidence();
    out.normal.toneBalance=out.reverse.toneBalance=balancedBlocks_?balances_/balancedBlocks_:0;
    return out;
  }
private:
  FrameProbe normal_,reverse_;
  float balances_=0;
  uint32_t balancedBlocks_=0;
  bool invalid_=false;
};

// A complete sweep of all four pairs, then a second independently received
// sweep choosing the same unique winner. Incomplete/gapped evidence restarts
// the sweep AND confirmation. No selection on a silent, tied or changed sweep.
class SequentialSearch {
public:
  void reset(){pair_=0;pending_=-1;selected_=-1;for(auto& e:scores_)e={};}
  size_t pair()const{return pair_;}
  int pending()const{return pending_;}
  int selected()const{return selected_;}
  bool submit(const WindowResult& window){
    if(selected_>=0)return false; // a selected profile stays until explicit reset
    if(!window.complete||window.normal.samples!=kWindowSamples||window.reverse.samples!=kWindowSamples){
      reset();return false;
    }
    scores_[2*pair_]=window.normal;scores_[2*pair_+1]=window.reverse;
    if(++pair_<kPairs)return false;
    const auto decision=choose(scores_);
    pair_=0;for(auto& e:scores_)e={};
    if(decision.index>=0&&decision.index==pending_){
      selected_=decision.index;pending_=-1;return true;
    }
    pending_=decision.index;return false;
  }
private:
  Evidence scores_[kCount]{};
  size_t pair_=0;
  int pending_=-1,selected_=-1;
};
// The existing decoder's spectral lock already holds for two seconds.
// Require another four seconds of genuinely unlocked processed audio
// before requalifying; idle mark may temporarily lose its paired-tone lock.
class LossWatch {
public:
  void reset(){unlocked_=0;}
  bool observe(bool locked,size_t samples){
    if(locked){reset();return false;}
    constexpr uint32_t limit=24000;
    unlocked_+=static_cast<uint32_t>(samples>limit-unlocked_?limit-unlocked_:samples);
    return unlocked_>=limit;
  }
private:
  uint32_t unlocked_=0;
};
static_assert(sizeof(WindowProbe)+sizeof(SequentialSearch)+sizeof(LossWatch)<1024,"bounded AUTO control state");
}
