#pragma once
#include "MfskDeviceService.h"

namespace mfsk {
constexpr uint8_t kPage=102;
enum class Stage : uint8_t { Idle, Starting, Receiving, Closing, Error };
enum class Failure : uint8_t { None, TuneUsb, Busy, Device, Restore };
struct SessionView {
    Stage stage=Stage::Idle;
    Mode mode=Mode::Mfsk16;
    Failure failure=Failure::None;
    uint32_t frequency=0;
    int16_t bfo=0;
    bool fresh=false;
    int deviceError=0;
    RxSnapshot rx{};
};
// A pure main-loop lifecycle, using an injected DeviceService in production
// and in host tests. No radio retune, volume boost or automatic restart.
class Session {
public:
    bool active()const{return v_.stage!=Stage::Idle;}
    const SessionView& view()const{return v_;}
    bool begin(Mode mode,uint32_t frequency,int16_t bfo,bool usb,uint32_t now){
        if(active()||(mode!=Mode::Mfsk16&&mode!=Mode::Mfsk32))return false;
        v_={};v_.mode=mode;v_.frequency=frequency;v_.bfo=bfo;
        v_.stage=usb?Stage::Starting:Stage::Error;
        v_.failure=usb?Failure::None:Failure::TuneUsb;
        startedAt_=now;lastSnapshotAt_=now;return true;
    }
    template<class Service> void close(Service& service){
        if(!active())return;
        service.requestStop();v_.stage=Stage::Closing;v_.fresh=false;
    }
    template<class Service> bool tick(Service& service,bool resourcesReady,bool wifiOff,
                                       bool radioStable,uint32_t now,int64_t nowUs){
        if(!active())return false;
        if(v_.stage==Stage::Starting){
            if(!radioStable){v_.failure=Failure::TuneUsb;v_.stage=Stage::Error;}
            else if(now-startedAt_>=15000){v_.failure=Failure::Busy;v_.stage=Stage::Error;}
            else if(resourcesReady&&wifiOff){
                if(service.enter(v_.mode,true,true))v_.stage=Stage::Receiving;
                else {v_.failure=Failure::Device;v_.deviceError=service.error();service.requestStop();v_.stage=Stage::Error;}
            }
        }
        if(v_.stage==Stage::Receiving){
            if(!resourcesReady||!wifiOff||!radioStable||service.failed()){
                service.requestStop();v_.failure=Failure::Device;v_.deviceError=service.error();v_.fresh=false;v_.stage=Stage::Error;
            }else if(now-lastSnapshotAt_>=150){
                lastSnapshotAt_=now;RxSnapshot next;
                if(service.snapshot(next))v_.rx=next;
                v_.fresh=v_.rx.hasBlock&&nowUs>=v_.rx.lastBlockStartUs&&nowUs-v_.rx.lastBlockStartUs<=500000;
            }
        }
        // Error still reserves the radio until an explicit close and a
        // successful retirement. Start-failure cleanup is also cooperative.
        if(v_.stage==Stage::Closing){
            if(service.running())return false;
            if(!service.retire()){v_.failure=Failure::Restore;v_.deviceError=service.error();v_.stage=Stage::Error;return false;}
            v_={};return true;
        }
        return false;
    }
private:
    SessionView v_{};
    uint32_t startedAt_=0,lastSnapshotAt_=0;
};
}
