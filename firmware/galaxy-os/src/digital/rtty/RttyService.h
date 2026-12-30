#pragma once
#include <Arduino.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "RttyDecoder.h"
#include "RttyReceptionQuality.h"
#include "RttyAutoSearch.h"

// Dedicated ATS 6 kHz RTTY acquisition. The existing shared 4 kHz capture
// and all FTX engine/worker code remain unchanged.
class RttyService {
public:
  bool enter(bool wifiOff,float baud,bool remoteWifi=false);
  void exit(); // cooperative; no task deletion from another core
  bool retire(); // true only when the worker is no longer accessing resources
  bool active()const{return active_.load();}
  bool running()const{return running_.load();}
  void clearText();
  void resetDecoder();
  void setSpectrum(bool enabled);
  bool spectrumEnabled()const{return spectrumEnabled_;}
  void update(uint32_t now);
  const char* text()const{return shownText_;}
  const uint8_t* spectrumBins()const{return bins_;}
  bool signal()const{return signal_;}
  uint16_t audioLevel()const{return audioLevel_;}
  uint8_t quality()const{return quality_;}
  bool qualityFresh()const{return qualityFresh_;}
  bool framingReady()const{return framingReady_&&!autoSearching_.load();}
  float baud()const{return baud_;}
  uint8_t polarity()const{return polarity_;}
  float markHz()const{return mark_;}
  float spaceHz()const{return space_;}
  float toneCenterHz()const{return (mark_+space_)*0.5f;}
  bool setBaud(float baud);
  bool setPolarity(uint8_t polarity);
  bool setAuto(bool enabled);
  bool autoEnabled()const{return autoEnabled_;}
  bool autoSearching()const{return autoSearching_.load();}
  bool autoPaused()const{return autoPaused_.load();}
  uint8_t autoPair()const{return autoPair_;}
  uint8_t autoPass()const{return autoPass_;}
  uint8_t autoProgress()const{return autoProgress_;}
  uint16_t shift()const{return shift_;}
  // Used only by the RTTY preset session; manual mode unchanged.
  bool setAutoPaused(bool paused);
  bool setAutoPreset(float baud);
  void invalidateAuto(){if(autoEnabled_)autoRestartRequested_.store(true);}
private:
  static constexpr uint32_t kSampleRate=6000;
  static constexpr size_t kBlock=30,kText=512,kWindow=256;
  struct Buffers {
    rtty::Decoder decoder;
    rttyAuto::WindowProbe probe;
    rttyAuto::SequentialSearch search;
    rttyAuto::LossWatch loss;
    bool autoActive=false,autoPaused=false,searching=false,freshProfile=false;
    int selectedProfile=-1;
    uint8_t actualProfile=0;
    uint32_t profileEpoch=0;
    char text[kText+1]{};
    float spectrum[kWindow]{};
    float window[kWindow]{};
    size_t spectrumCount=0;
    float dc=2048.0f,devSum=0;
    uint32_t devCount=0,telemetryBlocks=0;
    uint16_t level=0;
  };
  static void taskEntry(void* context);
  static void decodedChar(void* context,char c);
  static void autoSoft(void* context,float value);
  void task();
  void consume(const int16_t* samples,size_t count);
  void release();
  Buffers* buffers_=nullptr;
  SemaphoreHandle_t lock_=nullptr;
  std::atomic<bool> active_{false},running_{false};
  bool spectrumEnabled_=false,signal_=false;
  bool autoEnabled_=false; // main/session thread only
  std::atomic<bool> autoSearching_{false},autoPaused_{false},autoRestartRequested_{false};
  uint32_t missingSamples_=0;bool unknownGap_=false; // capture worker only
  uint32_t visibleProfileEpoch_=0;
  float manualBaud_=45.45f;
  uint8_t manualPolarity_=0,autoPair_=0,autoPass_=1,autoProgress_=0;
  uint16_t shift_=170;
  char shownText_[kText+1]{};
  uint8_t bins_[32]{};
  uint16_t audioLevel_=0;
  float baud_=45.45f,mark_=0,space_=0;
  uint8_t polarity_=0,quality_=0;
  bool qualityFresh_=false,framingReady_=false;
  RttyQuality::Freshness qualityFreshness_{};
  void clearQualityLocked();
  void configureLocked(float baud);
  void configureAutoTrialLocked(size_t pair);
  void configureAutoSelectedLocked(int selected);
  void startAutoSearchLocked(bool clearText);
  void finishAutoWindowLocked();
  void resetManualLocked();
  void stopAutoLocked();
  uint32_t lastUiMs_=0,lastToneMs_=0,lastSpectrumMs_=0;
};
