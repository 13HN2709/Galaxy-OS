#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Main-loop-only presentation lease. No tuner ownership, persistence or
// decoder/capture state. Tokens identify a single consenting app connection.
class AppViewSession {
public:
  static constexpr uint32_t kTimeoutMs=12000;
  static bool valid(const char* token){
    if(!token||strlen(token)!=32)return false;
    for(size_t i=0;i<32;++i){const char c=token[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;}
    return true;
  }
  bool active(uint32_t now) const {return token_[0]&&now-touched_<kTimeoutMs;}
  bool owns(const char* token,uint32_t now) const {return active(now)&&valid(token)&&strcmp(token_,token)==0;}
  bool fft(uint32_t now)const{return active(now)&&fft_;}
  void clear(){token_[0]=0;fft_=false;touched_=0;}
  void tick(bool allowed,uint32_t now){if(!allowed||!active(now))clear();}
  bool start(const char* token,bool allowed,uint32_t now){
    if(!allowed||!valid(token))return false;
    tick(true,now);
    if(active(now))return false;
    memcpy(token_,token,33);touched_=now;fft_=false;return true;
  }
  bool touch(const char* token,bool fft,uint32_t now){
    if(!owns(token,now))return false;
    touched_=now;fft_=fft;return true;
  }
  void stop(const char* token,uint32_t now){if(owns(token,now))clear();}
private:
  char token_[33]{};
  uint32_t touched_=0;
  bool fft_=false;
};

// Observe only completed existing FFT history generations from the main
// task. Do not copy/compute ADC or FFT samples here; exclude retune transients.
class AppWaterfallExport {
public:
  static constexpr uint8_t kMaxRows=24;
  static constexpr uint32_t kSettleMs=220;
  void observe(bool available,uint32_t hz,uint8_t mode,uint32_t generation,uint32_t now){
    if(!available){if(present_)present_=false;return;}
    if(!present_||hz!=hz_||mode!=mode_||generation<last_){
      present_=true;hz_=hz;mode_=mode;base_=last_=generation;changed_=seen_=now;
      if(++epoch_==0)++epoch_;
      return;
    }
    if(generation!=last_)seen_=now;
    last_=generation;
    if(now-changed_<kSettleMs)base_=generation;
  }
  uint8_t rows(uint32_t hz,uint8_t mode,uint32_t generation,uint8_t count,uint32_t now)const{
    if(!present_||hz!=hz_||mode!=mode_||generation!=last_||generation<=base_||
       now-changed_<kSettleMs||now-seen_>1000)return 0;
    uint32_t n=generation-base_;
    if(n>count)n=count;
    if(n>kMaxRows)n=kMaxRows;
    return static_cast<uint8_t>(n);
  }
  uint32_t epoch()const{return epoch_;}
private:
  bool present_=false;
  uint32_t hz_=0,base_=0,last_=0,changed_=0,seen_=0,epoch_=0;
  uint8_t mode_=0;
};
