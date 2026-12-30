#pragma once
#include "RttyService.h"
#include <math.h>
#include "../../programmes/ManualTuning.h"
#include "../../radio/DecoderFrequencyList.h"

namespace RttySession {
constexpr uint8_t kPage=82,kActionCount=11;
enum Action:uint8_t{ActionFrequencies=0,ActionBfo=1,ActionProfile=2,ActionBaud=3,ActionPolarity=4,ActionVolume=5,ActionClear=6,ActionReset=7,ActionSpectrum=8,ActionBack=9,ActionExit=10};
enum class Stage:uint8_t{Idle,Starting,Active,Closing,Error};
struct View {
  Stage stage=Stage::Idle;
  bool actions=false,editing=false,presets=false,spectrum=false,signal=false,busy=false;
  uint8_t action=0,preset=0,volume=0;
  uint32_t frequency=0;
  int bfo=0;
  bool bfoAuto=true;
  uint8_t polarity=0,autoPair=0,autoPass=1,autoProgress=0;
  float baud=45.45f,mark=0,space=0;
  uint16_t shift=170;
  bool autoEnabled=false,autoSearching=false,autoPaused=false;
  uint16_t level=0;
  uint8_t quality=0;
  bool qualityFresh=false,framingReady=false;
  const char* text="";
  const uint8_t* bins=nullptr;
  const char* error="";
};
inline uint8_t presetCount(){uint8_t n=0;for(uint8_t i=0;i<kDecoderFrequencyPresetCount;++i)if(kDecoderFrequencyPresets[i].decoder==DecoderKind::RTTY)++n;return n;}
inline const DecoderFrequencyPreset* presetAt(uint8_t wanted){
  for(uint8_t i=0;i<kDecoderFrequencyPresetCount;++i)
    if(kDecoderFrequencyPresets[i].decoder==DecoderKind::RTTY){if(!wanted)return &kDecoderFrequencyPresets[i];--wanted;}
  return nullptr;
}
class Controller {
public:
  bool active()const{return stage_!=Stage::Idle;}
  bool spectrum()const{return stage_==Stage::Active&&decoderSpectrum_;}
  bool begin(RadioCore& radio,uint32_t now,float baud=45.45f,bool remoteWifi=false){
    if(active()||!radio.isReady())return false;
    remoteWifi_=remoteWifi;stage_=Stage::Starting;startAt_=now;volumeBefore_=radio.volume();volumeChanged_=false;
    startBaud_=baud==50.0f?50.0f:45.45f;bfoAtEntry_=radio.bfoOffsetHz();bfoAuto_=true;lastAuto_=0;
    actions_=editing_=presets_=decoderSpectrum_=false;action_=preset_=0;
    previewValid_=previewPending_=previewActive_=false;applyKind_=ApplyKind::None;closing_=false;
    autoPresetPaused_=false;pendingAutoPresetBaud_=0;error_="";return true;
  }
  Stage stage()const{return stage_;}
  bool setRemoteVolume(RadioCore& radio,uint8_t value){if(!remoteWifi_||stage_!=Stage::Active||value>63||!radio.setVolume(value))return false;volumeChanged_=true;return true;}
  View view(const RadioCore& radio,const RttyService& service)const{
    View v;v.stage=stage_;v.actions=actions_;v.editing=editing_;v.presets=presets_;
    v.spectrum=decoderSpectrum_;v.signal=service.signal();v.busy=applyKind_!=ApplyKind::None||previewPending_;
    v.action=action_;v.preset=preset_;v.volume=radio.volume();v.frequency=radio.snapshot().frequencyKHz;
    v.bfo=radio.bfoOffsetHz();v.bfoAuto=bfoAuto_;v.baud=service.baud();v.polarity=service.polarity();v.mark=service.markHz();v.space=service.spaceHz();v.level=service.signal()?500:0;v.text=service.text();v.bins=service.spectrumBins();v.error=error_;
    v.quality=service.quality();v.qualityFresh=service.qualityFresh();v.framingReady=service.framingReady();
    v.shift=service.shift();v.autoEnabled=service.autoEnabled();v.autoSearching=service.autoSearching();v.autoPaused=service.autoPaused();
    v.autoPair=service.autoPair();v.autoPass=service.autoPass();v.autoProgress=service.autoProgress();
    return v;
  }
  bool close(RadioCore& radio,RttyService& service){
    if(!active())return true;
    closing_=true;stage_=Stage::Closing;service.exit();decoderSpectrum_=false;previewPending_=false;
    if(previewValid_&&applyKind_==ApplyKind::None)startRestore(radio);return false;
  }
  // Returns true only after worker retired, receiver/volume restored.
  bool tick(RadioCore& radio,RttyService& service,bool resourcesReady,bool wifiOff,uint32_t now){
    if(stage_==Stage::Starting){
      if(now-startAt_>=10000){fail("AUDIO / WLAN BUSY");return false;}
      if(!resourcesReady||(!wifiOff&&!remoteWifi_))return false;
      // Keep the receiver\'s current user-selected volume; no forced decoder boost.
      if(!service.enter(wifiOff,startBaud_,remoteWifi_)){restoreVolume(radio);fail("AUDIO INPUT UNAVAILABLE");return false;}
      stage_=Stage::Active;return false;
    }
    if(stage_==Stage::Idle)return false;
    service.update(now);
    if(applyKind_!=ApplyKind::None){
      const auto outcome=apply_.tick(radio);
      if(outcome==ManualTuning::Apply::Result::Running)return false;
      const auto kind=applyKind_;applyKind_=ApplyKind::None;
      if(outcome!=ManualTuning::Apply::Result::Done){
        if(kind==ApplyKind::Restore){service.exit();fail("RADIO RESTORE FAILED");return false;}
        error_="RTTY PRESET FAILED";startRestore(radio);return false;
      }
      if(kind==ApplyKind::Restore){
        if(!radio.restoreAudioOutputState(original_.audio)){service.exit();fail("AUDIO RESTORE FAILED");return false;}
        previewValid_=previewActive_=previewPending_=false;presets_=false;service.resetDecoder();
      }else if(closing_){startRestore(radio);return false;}
      else if(kind==ApplyKind::Commit){
        if(!radio.restoreAudioOutputState(original_.audio)){error_="AUDIO RESTORE FAILED";startRestore(radio);return false;}
        finishPreset(radio,service);
      }else{
        previewActive_=true;
        if(!radio.restoreAudioOutputState(original_.audio)){error_="PREVIEW AUDIO FAILED";startRestore(radio);return false;}
        service.resetDecoder();
      }
    }
    if(stage_==Stage::Closing){
      if(previewValid_){startRestore(radio);return false;}
      if(!service.retire())return false;
      if(radio.bfoOffsetHz()!=bfoAtEntry_&&!radio.setBfoOffsetHz(bfoAtEntry_)){fail("BFO RESTORE FAILED");return false;}
      if(!restoreVolume(radio)){fail("VOLUME RESTORE FAILED");return false;}
      stage_=Stage::Idle;return true;
    }
    if(stage_==Stage::Active&&presets_&&previewPending_&&now-previewAt_>=2000){
      previewPending_=false;beginPreset(radio,false);
    }
    // Preset preview is audible, but AUTO never qualifies across a mixed-frequency window.
    if(stage_==Stage::Active&&!presets_&&applyKind_==ApplyKind::None&&autoPresetPaused_){
      if(pendingAutoPresetBaud_>0){
        if(!service.setAutoPreset(pendingAutoPresetBaud_))return false;
        pendingAutoPresetBaud_=0;error_="";
      }
      if(service.setAutoPaused(false))autoPresetPaused_=false;
    }
    // Same automatic BFO search as ATS: ±250 Hz from session/preset
    // entry, 18 Hz deadband, up to 8 Hz correction every 500 ms.
    if(stage_==Stage::Active&&!presets_&&applyKind_==ApplyKind::None&&bfoAuto_&&!service.autoSearching()&&service.signal()&&(!service.autoEnabled()||(service.markHz()>0&&service.spaceHz()>0))&&now-lastAuto_>=500){
      const float error=2210.0f-service.toneCenterHz();
      if(fabsf(error)>18.0f){const int correction=constrain(static_cast<int>(lroundf(error)),-8,8);applyBfo(radio,radio.bfoOffsetHz()+correction);lastAuto_=now;}
    }
    return false;
  }
  void rotate(int16_t delta,RadioCore& radio,RttyService& service,uint32_t now){
    if(stage_!=Stage::Active||!delta||applyKind_!=ApplyKind::None)return;
    if(!actions_){
      if(!bfoAuto_&&ManualTuning::ssb(radio.snapshot().modulation)){
        const int32_t target=boundedBfo(static_cast<int32_t>(radio.bfoOffsetHz())+static_cast<int32_t>(delta)*5);
        if(target!=radio.bfoOffsetHz()){
          if(service.autoEnabled())service.invalidateAuto();
          applyBfo(radio,target);
          if(service.autoEnabled())service.invalidateAuto();
        }
      }
      return;
    }
    if(presets_){
      if(previewActive_&&!radio.setAudioOutputState(false,true)){error_="PREVIEW MUTE FAILED";startRestore(radio);return;}
      preset_=wrap(preset_,delta>0?1:-1,presetCount()+1);
      previewPending_=preset_<presetCount();previewAt_=now;return;
    }
    if(editing_){
      if(action_==ActionBaud){const auto choice=wrap(service.baud()==50.0f?1:0,delta,2);service.setBaud(choice?50.0f:45.45f);lastAuto_=0;}
      else if(action_==ActionPolarity){service.setPolarity(wrap(service.polarity(),delta,2));lastAuto_=0;}
      else if(action_==ActionVolume){const int next=constrain(static_cast<int>(radio.volume())+delta,0,63);if(radio.setVolume(next))volumeChanged_=true;}
      return;
    }
    action_=wrap(action_,delta,kActionCount);
  }
  void click(RadioCore& radio,RttyService& service,uint32_t now){
    if(stage_==Stage::Error){close(radio,service);return;}
    if(stage_!=Stage::Active||applyKind_!=ApplyKind::None)return;
    if(!actions_){actions_=true;editing_=false;action_=0;return;}
    if(presets_){
      if(preset_>=presetCount()){previewPending_=false;startRestore(radio);}
      else{previewPending_=false;if(previewActive_&&appliedPreset_==preset_){
        if(!radio.restoreAudioOutputState(original_.audio)){error_="AUDIO RESTORE FAILED";startRestore(radio);return;}
        finishPreset(radio,service);
      }else beginPreset(radio,true);}
      return;
    }
    if(editing_){editing_=false;return;}
    switch(action_){
      case ActionFrequencies:
        if(!ManualTuning::captureState(radio,original_)){error_="RADIO STATE UNAVAILABLE";return;}
        if(service.autoEnabled()){
          if(!service.setAutoPaused(true)){error_="RTTY AUTO BUSY";return;}
          autoPresetPaused_=true;
        }
        previewValid_=true;previewActive_=false;previewPending_=true;previewAt_=now;presets_=true;preset_=0;break;
      case ActionBfo:bfoAuto_=!bfoAuto_;lastAuto_=0;break;
      case ActionProfile:
        if(!service.setAuto(!service.autoEnabled()))error_="RTTY AUTO BUSY";
        else{error_="";lastAuto_=0;}
        break;
      case ActionBaud:case ActionPolarity:
        // Selecting either manual field exits AUTO and restores the saved
        // manual values before the encoder edits the selected field.
        if(service.autoEnabled()&&!service.setAuto(false)){error_="RTTY AUTO BUSY";break;}
        error_="";editing_=true;break;
      case ActionVolume:editing_=true;break;
      case ActionClear:service.clearText();break;
      case ActionReset:service.resetDecoder();lastAuto_=0;break;
      case ActionSpectrum:service.setSpectrum(!decoderSpectrum_);decoderSpectrum_=service.spectrumEnabled();break;
      case ActionBack:actions_=false;break;
      case ActionExit:close(radio,service);break;
    }
  }
private:
  enum class ApplyKind:uint8_t{None,Preview,Commit,Restore};
  Stage stage_=Stage::Idle;ApplyKind applyKind_=ApplyKind::None;
  bool remoteWifi_=false;
  bool actions_=false,editing_=false,presets_=false,decoderSpectrum_=false,closing_=false,volumeChanged_=false;
  bool previewValid_=false,previewPending_=false,previewActive_=false;
  uint8_t action_=0,preset_=0,appliedPreset_=0,volumeBefore_=0;
  uint32_t startAt_=0,previewAt_=0,lastAuto_=0;
  float startBaud_=45.45f,pendingAutoPresetBaud_=0;
  int16_t bfoAtEntry_=0;
  bool bfoAuto_=true,autoPresetPaused_=false;
  const char* error_="";
  ManualTuning::State original_{};ManualTuning::Apply apply_;
  static uint8_t wrap(uint8_t index,int delta,int count){int n=(static_cast<int>(index)+delta)%count;return static_cast<uint8_t>(n<0?n+count:n);}
  void fail(const char* msg){error_=msg;stage_=Stage::Error;}
  bool restoreVolume(RadioCore& radio){if(!volumeChanged_)return true;if(!radio.setVolume(volumeBefore_))return false;volumeChanged_=false;return true;}
  void startRestore(RadioCore& radio){
    previewPending_=false;
    if(!previewValid_){presets_=false;return;}
    if(!previewActive_&&applyKind_==ApplyKind::None){
      if(!radio.restoreAudioOutputState(original_.audio)){fail("AUDIO RESTORE FAILED");return;}
      previewValid_=false;presets_=false;return;
    }
    if(!radio.setAudioOutputState(false,true)){fail("RESTORE MUTE FAILED");return;}
    apply_.begin(original_.slot,original_.bfo,original_.ssbBandwidth,original_.patch,true);applyKind_=ApplyKind::Restore;
  }
  int32_t boundedBfo(int32_t value)const{
    return constrain(constrain(value,static_cast<int32_t>(bfoAtEntry_)-250,static_cast<int32_t>(bfoAtEntry_)+250),-16000,16000);
  }
  void applyBfo(RadioCore& radio,int32_t value){
    if(!ManualTuning::ssb(radio.snapshot().modulation))return;
    radio.setBfoOffsetHz(static_cast<int16_t>(boundedBfo(value)));
  }
  void finishPreset(RadioCore& radio,RttyService& service){
    const auto* p=presetAt(preset_);
    previewValid_=previewActive_=previewPending_=false;presets_=false;actions_=false;
    if(p){
      if(service.autoEnabled()){
        if(!service.setAutoPreset(p->recommendedBaud)){pendingAutoPresetBaud_=p->recommendedBaud;error_="RTTY AUTO BUSY";}
      }else{service.setBaud(p->recommendedBaud);service.setPolarity(0);}
    }
    service.resetDecoder();lastAuto_=0;bfoAtEntry_=radio.bfoOffsetHz();
  }
  void beginPreset(RadioCore& radio,bool commit){
    const auto* preset=presetAt(preset_);
    if(!preset||!previewValid_){error_="RTTY PRESET INVALID";return;}
    auto target=ManualTuning::broadbandPreset(radio,preset->modulation,preset->frequencyKHz);
    // ATS preset index 4 is the 3 kHz SSB filter in both tables.
    target.bandwidth=preset->bandwidthChoice;
    if(!ManualTuning::valid(target,radio)||!radio.setAudioOutputState(false,true)){error_="RTTY PRESET INVALID";startRestore(radio);return;}
    previewActive_=true;appliedPreset_=preset_;apply_.begin(target,preset->bfoOffsetHz,original_.ssbBandwidth,original_.patch);
    applyKind_=commit?ApplyKind::Commit:ApplyKind::Preview;
  }
};
}
