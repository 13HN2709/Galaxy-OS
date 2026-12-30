#include "RttyService.h"
#include "../../system/MemoryManager.h"
#include "../../system/BootDiagnostics.h"
#include <esp_timer.h>
#include <math.h>
#include <new>
#include <string.h>

bool RttyService::enter(bool wifiOff,float baud,bool remoteWifi){
#if defined(LILYGO_SI473X)
  (void)wifiOff;(void)baud;(void)remoteWifi;return false; // GPIO11 is SPI MOSI on this profile.
#else
  if((!wifiOff&&!remoteWifi)||running()||active()||!retire())return false;
  lock_=xSemaphoreCreateMutex();if(!lock_)return false;
  void* memory=MemoryManager::allocate(sizeof(Buffers),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT,"RTTY decoder");
  if(!memory){release();return false;}
  buffers_=new(memory) Buffers{};
  autoEnabled_=false;autoSearching_.store(false);autoPaused_.store(false);autoRestartRequested_.store(false);
  missingSamples_=0;unknownGap_=false;visibleProfileEpoch_=0;autoPair_=0;autoPass_=1;autoProgress_=0;
  buffers_->decoder.ctx=this;buffers_->decoder.onChar=decodedChar;polarity_=0;buffers_->decoder.setReverse(false);configureLocked(baud==50.0f?50.0f:45.45f);
  for(size_t i=0;i<kWindow;++i)buffers_->window[i]=0.5f-0.5f*cosf(6.28318530718f*(i+0.5f)/kWindow);
  spectrumEnabled_=false;signal_=false;audioLevel_=0;mark_=space_=0;lastToneMs_=lastUiMs_=lastSpectrumMs_=0;
  shownText_[0]=0;memset(bins_,0,sizeof(bins_));
  pinMode(11,INPUT);
  active_.store(true);running_.store(true);
  if(xTaskCreatePinnedToCore(taskEntry,"rtty-6k-capture",4096,this,3,nullptr,0)!=pdPASS){
    active_.store(false);running_.store(false);release();return false;
  }
  return true;
#endif
}
void RttyService::exit(){active_.store(false);}
bool RttyService::retire(){if(running())return false;release();return true;}
void RttyService::release(){
  if(buffers_){buffers_->~Buffers();MemoryManager::deallocate(buffers_);buffers_=nullptr;}
  if(lock_){vSemaphoreDelete(lock_);lock_=nullptr;}
  spectrumEnabled_=false;autoEnabled_=false;autoSearching_.store(false);autoPaused_.store(false);autoRestartRequested_.store(false);
}
void RttyService::taskEntry(void* c){static_cast<RttyService*>(c)->task();}
void RttyService::task(){
  int16_t samples[kBlock];size_t count=0;uint64_t index=0;
  int64_t base=esp_timer_get_time(),next=base;
  int64_t lastIdlePause=base;
  while(active()){
    while(active()&&esp_timer_get_time()<next)taskYIELD();
    if(!active())break;
    ++index;next=base+static_cast<int64_t>(index*1000000ULL/kSampleRate);
    int value=analogRead(11);if(value<0)value=2048;
    samples[count++]=static_cast<int16_t>(value);
    if(count==kBlock){consume(samples,count);count=0;}
    // Retain ATS's periodic idle-task opportunity for watchdog safety.
    // A late sample may reset index repeatedly; keep the existing idle pause even then.
    if(index%(kSampleRate/2)==0||esp_timer_get_time()-lastIdlePause>=500000){
      const int64_t beforePause=esp_timer_get_time();
      vTaskDelay(1);base=next=esp_timer_get_time();index=0;lastIdlePause=base;
      if(base-beforePause>10000)unknownGap_=true; // observation, idle pause unchanged
    }
    if(esp_timer_get_time()-next>10000){unknownGap_=true;base=next=esp_timer_get_time();index=0;}
  }
  BootDiagnostics::printf("[RTTY][TASK] stopped; stack_high_water=%u",static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
  // Last memory access before retiring; main may now release all buffers.
  running_.store(false);
  vTaskDelete(nullptr);
}
void RttyService::decodedChar(void* c,char value){
  auto& self=*static_cast<RttyService*>(c);
  auto& b=*self.buffers_;
  if(b.autoActive&&(b.searching||b.autoPaused||self.autoRestartRequested_.load()))return;
  char* text=b.text;size_t n=strlen(text);
  if(value=='\r')return;
  if(n>=kText){memmove(text,text+1,kText-1);n=kText-1;}
  text[n]=value;text[n+1]=0;
}
void RttyService::autoSoft(void* c,float value){
  auto& self=*static_cast<RttyService*>(c);auto& b=*self.buffers_;
  if(!b.autoPaused)b.probe.push(value,b.decoder.locked());
}
void RttyService::consume(const int16_t* samples,size_t count){
  if(!active()||!lock_)return;
  if(xSemaphoreTake(lock_,0)!=pdTRUE){
    // Known missing blocks; the ADC and existing nonblocking lock policy are unchanged.
    missingSamples_=static_cast<uint32_t>(missingSamples_+count>6000?6000:missingSamples_+count);return;
  }
  auto& b=*buffers_;
  if(!b.autoActive){
    b.decoder.process(samples,count);
  }else if(!b.autoPaused){
    const bool requested=autoRestartRequested_.exchange(false);
    const bool justConfigured=b.freshProfile;
    b.freshProfile=false;
    if(requested||(!justConfigured&&(unknownGap_||missingSamples_>60))){
      // An unknown discontinuity or retune invalidates the whole confirmation.
      startAutoSearchLocked(false);b.freshProfile=false;
    }else if(!justConfigured&&missingSamples_){
      if(b.searching){
        b.probe.missing(missingSamples_);
        if(b.probe.ready()){finishAutoWindowLocked();b.freshProfile=false;}
      }else if(b.selectedProfile>=0){
        // Keep the accepted profile, but never frame across a missing PCM block.
        configureAutoSelectedLocked(b.selectedProfile);b.freshProfile=false;
      }
    }
    b.decoder.process(samples,count);
    if(b.searching){
      b.probe.observeBalance(b.decoder.toneBalance(),b.decoder.locked());
      if(b.probe.ready())finishAutoWindowLocked();
    }else if(b.loss.observe(b.decoder.locked(),count)){
      startAutoSearchLocked(false);
    }
  }
  missingSamples_=0;unknownGap_=false;++b.telemetryBlocks;
  for(size_t i=0;i<count;++i){
    const float value=samples[i];
    if(spectrumEnabled_&&b.spectrumCount<kWindow)b.spectrum[b.spectrumCount++]=(value-b.dc)/2048.0f;
    b.dc+=(value-b.dc)*0.001f;b.devSum+=fabsf(value-b.dc);
    if(++b.devCount>=kSampleRate/2){b.level=static_cast<uint16_t>(b.devSum/b.devCount);b.devCount=0;b.devSum=0;}
  }
  xSemaphoreGive(lock_);
}
void RttyService::clearText(){
  if(!active()||!lock_)return;
  if(xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return;
  buffers_->text[0]=shownText_[0]=0;xSemaphoreGive(lock_);
}
void RttyService::resetDecoder(){
  if(!active()||!lock_)return;
  if(xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return;
  if(buffers_->autoActive){startAutoSearchLocked(true);shownText_[0]=0;clearQualityLocked();}
  else resetManualLocked();
  xSemaphoreGive(lock_);
}
void RttyService::setSpectrum(bool enabled){
  if(!active()||!lock_)return;
  if(xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return;
  spectrumEnabled_=enabled;buffers_->spectrumCount=0;memset(bins_,0,sizeof(bins_));xSemaphoreGive(lock_);
}
void RttyService::update(uint32_t now){
  if(!active()||!lock_)return;
  const bool updateText=now-lastUiMs_>=100;
  const bool spectrumTick=spectrumEnabled_&&now-lastSpectrumMs_>=33;
  if(!updateText&&!spectrumTick)return;
  float frame[kWindow];bool spectrumReady=false;
  if(xSemaphoreTake(lock_,0)!=pdTRUE){
    if(updateText){qualityFresh_=!autoPaused_.load()&&qualityFreshness_.fresh(now);if(!qualityFresh_){quality_=0;framingReady_=false;}}
    return;
  }
  if(updateText){
    lastUiMs_=now;memcpy(shownText_,buffers_->text,sizeof(shownText_));
    auto& b=*buffers_;auto& d=b.decoder;
    if(visibleProfileEpoch_!=b.profileEpoch){
      visibleProfileEpoch_=b.profileEpoch;
      qualityFreshness_.reset(b.telemetryBlocks,d.validFrames());
    }
    if(b.autoActive){
      const auto profile=rttyAuto::kProfiles[b.actualProfile];
      baud_=profile.baud;shift_=profile.shift;polarity_=profile.reverse?1:0;
      autoPair_=static_cast<uint8_t>(b.search.pair());autoPass_=b.search.pending()>=0?2:1;
      autoProgress_=static_cast<uint8_t>(b.probe.samples()*100u/rttyAuto::kWindowSamples);
    }
    signal_=!b.autoPaused&&d.locked();
    // Do not display experimental mark/space polarity before confirmation.
    mark_=signal_&&!b.searching?d.markHz():0;space_=signal_&&!b.searching?d.spaceHz():0;
    audioLevel_=b.level;
    qualityFreshness_.observe(b.telemetryBlocks,d.validFrames(),now);
    qualityFresh_=!b.autoPaused&&qualityFreshness_.fresh(now);
    quality_=qualityFresh_?RttyQuality::percent(d.toneContrast()):0;
    framingReady_=!b.searching&&signal_&&qualityFreshness_.framing(now,d.framingStreak());
  }
  if(spectrumTick&&buffers_->spectrumCount==kWindow){
    lastSpectrumMs_=now;
    for(size_t i=0;i<kWindow;++i)frame[i]=buffers_->spectrum[i]*buffers_->window[i];
    buffers_->spectrumCount=0;spectrumReady=true;
  }
  xSemaphoreGive(lock_);
  if(!spectrumReady)return;
  // Same 32-bin, 250 Hz + 100 Hz spacing display. Do not alias beyond
  // the 6 kHz sampler's Nyquist, and clamp before conversion.
  for(uint8_t b=0;b<32;++b){
    const float hz=250.0f+b*100.0f;
    if(hz>=kSampleRate/2){bins_[b]=0;continue;}
    const float coeff=2.0f*cosf(6.28318530718f*hz/kSampleRate);
    float q1=0,q2=0;
    for(size_t n=0;n<kWindow;++n){const float q0=frame[n]+coeff*q1-q2;q2=q1;q1=q0;}
    const float p=q1*q1+q2*q2-coeff*q1*q2;
    const float mag=sqrtf(p>0?p:0)*2.2f;
    const uint8_t height=mag>=9.0f?9:static_cast<uint8_t>(mag);
    if(height>bins_[b])bins_[b]=height;else if(bins_[b])--bins_[b];
  }
}

void RttyService::clearQualityLocked(){
  qualityFreshness_.reset(buffers_->telemetryBlocks,buffers_->decoder.validFrames());
  quality_=0;qualityFresh_=framingReady_=false;
}
void RttyService::resetManualLocked(){
  auto& b=*buffers_;b.decoder.onSoft=nullptr;b.decoder.setReverse(polarity_==1);
  b.decoder.reset();b.text[0]=shownText_[0]=0;mark_=space_=0;signal_=false;lastToneMs_=0;clearQualityLocked();
}
void RttyService::configureLocked(float baud){
  baud_=baud;shift_=baud==50.0f?450:170;
  auto& b=*buffers_;b.actualProfile=static_cast<uint8_t>((baud==50.0f?2:0)+polarity_);
  b.decoder.configure(static_cast<int>(lroundf(kSampleRate/baud)),2125.0f,400.0f,static_cast<float>(kSampleRate/2-100-shift_),shift_);
  resetManualLocked();
}
void RttyService::configureAutoTrialLocked(size_t pair){
  auto& b=*buffers_;b.searching=true;b.freshProfile=true;
  b.actualProfile=static_cast<uint8_t>(pair*2);const auto profile=rttyAuto::kProfiles[b.actualProfile];
  const int period=static_cast<int>(lroundf(kSampleRate/profile.baud));
  b.decoder.onSoft=autoSoft;b.decoder.setReverse(false);
  b.decoder.configure(period,2125.0f,400.0f,static_cast<float>(kSampleRate/2-100-profile.shift),profile.shift);
  b.decoder.reset();b.probe.reset(static_cast<float>(period));b.loss.reset();++b.profileEpoch;
  autoSearching_.store(true);
}
void RttyService::configureAutoSelectedLocked(int selected){
  auto& b=*buffers_;b.searching=false;b.freshProfile=true;
  if(b.selectedProfile>=0&&b.selectedProfile!=selected)b.text[0]=0;
  b.selectedProfile=selected;b.actualProfile=static_cast<uint8_t>(selected);const auto profile=rttyAuto::kProfiles[b.actualProfile];
  b.decoder.onSoft=nullptr;b.decoder.setReverse(profile.reverse);
  b.decoder.configure(static_cast<int>(lroundf(kSampleRate/profile.baud)),2125.0f,400.0f,static_cast<float>(kSampleRate/2-100-profile.shift),profile.shift);
  b.decoder.reset();b.loss.reset();++b.profileEpoch;
  autoSearching_.store(false);
}
void RttyService::startAutoSearchLocked(bool clearText){
  auto& b=*buffers_;b.search.reset();
  if(clearText){b.text[0]=0;b.selectedProfile=-1;}
  configureAutoTrialLocked(b.search.pair());
}
void RttyService::finishAutoWindowLocked(){
  auto& b=*buffers_;
  if(b.search.submit(b.probe.result())){
    configureAutoSelectedLocked(b.search.selected());
    return;
  }
  configureAutoTrialLocked(b.search.pair());
}
void RttyService::stopAutoLocked(){
  auto& b=*buffers_;b.autoActive=false;b.autoPaused=false;b.searching=false;b.selectedProfile=-1;
  autoEnabled_=false;autoSearching_.store(false);autoPaused_.store(false);autoRestartRequested_.store(false);
  polarity_=manualPolarity_;configureLocked(manualBaud_);
}
bool RttyService::setAuto(bool enabled){
  if(!active()||!lock_||xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return false;
  if(enabled!=autoEnabled_){
    if(enabled){
      manualBaud_=baud_;manualPolarity_=polarity_;
      autoEnabled_=true;buffers_->autoActive=true;buffers_->autoPaused=false;
      autoPaused_.store(false);autoRestartRequested_.store(false);
      autoPair_=0;autoPass_=1;autoProgress_=0;startAutoSearchLocked(true);
      shownText_[0]=0;mark_=space_=0;signal_=false;clearQualityLocked();
    }else stopAutoLocked();
  }
  xSemaphoreGive(lock_);return true;
}
bool RttyService::setAutoPaused(bool paused){
  if(!autoEnabled_)return true;
  if(!active()||!lock_||xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return false;
  auto& b=*buffers_;b.autoPaused=paused;autoPaused_.store(paused);
  if(paused){b.searching=true;autoSearching_.store(true);}
  else{autoRestartRequested_.store(false);startAutoSearchLocked(true);shownText_[0]=0;}
  mark_=space_=0;signal_=false;clearQualityLocked();
  xSemaphoreGive(lock_);return true;
}
bool RttyService::setAutoPreset(float baud){
  if((baud!=45.45f&&baud!=50.0f)||!active()||!lock_||xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return false;
  if(autoEnabled_){
    manualBaud_=baud;manualPolarity_=0;startAutoSearchLocked(true);shownText_[0]=0;clearQualityLocked();
  }else{polarity_=0;configureLocked(baud);}
  xSemaphoreGive(lock_);return true;
}
bool RttyService::setBaud(float baud){
  if((baud!=45.45f&&baud!=50.0f)||!active()||!lock_||xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return false;
  if(autoEnabled_)stopAutoLocked();
  configureLocked(baud);xSemaphoreGive(lock_);return true;
}
bool RttyService::setPolarity(uint8_t polarity){
  if(polarity>1||!active()||!lock_||xSemaphoreTake(lock_,pdMS_TO_TICKS(20))!=pdTRUE)return false;
  if(autoEnabled_)stopAutoLocked();
  polarity_=polarity;resetManualLocked();
  xSemaphoreGive(lock_);return true;
}
