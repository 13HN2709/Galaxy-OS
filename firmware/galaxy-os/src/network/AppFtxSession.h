#pragma once
#include <stdint.h>

// Main task request/result state, not the decoder engine or slot lifecycle.
class AppFtxSession {
public:
  enum class Stage:uint8_t{Idle,Queued,Active,Failed};
  static constexpr uint32_t kTimeoutMs=8000;
  bool queue(uint32_t hz,bool fft,uint32_t now){
    if(busy()||hz<1800000||hz>30000000)return false;
    hz_=hz;fft_=fft;queuedAt_=now;stage_=Stage::Queued;stop_=false;reason_="";return true;
  }
  bool queued()const{return stage_==Stage::Queued;}
  bool active()const{return stage_==Stage::Active;}
  bool busy()const{return queued()||active();}
  bool stopWanted()const{return stop_;}
  bool timedOut(uint32_t now)const{return queued()&&now-queuedAt_>=kTimeoutMs;}
  bool fft()const{return fft_;}
  uint32_t hz()const{return hz_;}
  const char* reason()const{return reason_;}
  bool offline()const{return offline_;}
  const char* state()const{return queued()?"queued":active()?"active":stage_==Stage::Failed?"failed":"idle";}
  void requestStop(){if(busy())stop_=true;}
  void started(bool offline){if(queued()&&!stop_){stage_=Stage::Active;offline_=offline;}}
  void failed(const char* reason){stage_=Stage::Failed;reason_=reason;stop_=false;}
  void ended(){stage_=Stage::Idle;reason_="";stop_=false;offline_=false;}
private:
  Stage stage_=Stage::Idle;
  uint32_t hz_=0,queuedAt_=0;
  bool fft_=false,stop_=false,offline_=false;
  const char* reason_="";
};
