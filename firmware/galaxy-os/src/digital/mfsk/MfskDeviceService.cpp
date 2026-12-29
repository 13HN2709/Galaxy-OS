#include "MfskDeviceService.h"
#include "MfskExclusiveAudio.h"
#if defined(ARDUINO_ARCH_ESP32)
#include <sdkconfig.h>
#endif
#if defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(LILYGO_SI473X)
#include <Arduino.h>
#include <esp32-hal-periman.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/task.h>
#include <new>
#include "../../system/MemoryManager.h"
#include "../../system/BootDiagnostics.h"
#define MFSK_DEVICE_AVAILABLE 1
#endif

namespace mfsk {
#if defined(MFSK_DEVICE_AVAILABLE)
namespace {
PinBus registeredBus(int pin) {
    switch(perimanGetPinBusType(static_cast<uint8_t>(pin))) {
        case ESP32_BUS_TYPE_INIT:return PinBus::Unattached;
        case ESP32_BUS_TYPE_GPIO:return PinBus::Gpio;
        case ESP32_BUS_TYPE_ADC_ONESHOT:return PinBus::OneShot;
        case ESP32_BUS_TYPE_ADC_CONT:return PinBus::Continuous;
        default:return PinBus::Other;
    }
}
}
#endif
bool DeviceService::enter(Mode mode,bool exclusive,bool wifiOff) {
    if(data_||running()||!exclusive||!wifiOff||
       (mode!=Mode::Mfsk16&&mode!=Mode::Mfsk32))return false;
    error_=0;failed_.store(false);stop_.store(true);
#if defined(MFSK_DEVICE_AVAILABLE)
    constexpr uint32_t caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    // Leave room for both 6 KiB stacks, IDF driver and normal UI/network
    // allocations; actual target heap/stack headroom must be measured.
    if(heap_caps_get_free_size(caps)<sizeof(Data)+48*1024||
       heap_caps_get_largest_free_block(caps)<sizeof(Data)){error_=-10;return false;}
    void* memory=MemoryManager::allocate(sizeof(Data),caps,"MFSK RX");
    if(!memory){error_=-10;return false;}
    data_=new(memory) Data;
    const auto handoff=releaseLegacyAudio(exclusive,wifiOff,registeredBus,
        [](int pin){return perimanClearPinBus(static_cast<uint8_t>(pin));});
    if(handoff!=HandoffResult::Ready){
        error_=-20-static_cast<int>(handoff);
        retire();return false;
    }
    data_->epoch=data_->runtime.start(mode,1500.0f,125,3000,true);
    if(!data_->epoch||!data_->producer.openAfterExclusiveQuiescence(exclusive,wifiOff,data_->epoch)){
        error_=data_->producer.lastError();if(!error_)error_=-30;
        requestStop();retire();return false;
    }
    data_->startedUs=esp_timer_get_time();
    stop_.store(false,std::memory_order_release);
    workerRunning_.store(true,std::memory_order_release);
    if(xTaskCreatePinnedToCore(workerEntry,"mfsk-dsp",6144,this,1,nullptr,1)!=pdPASS){
        workerRunning_.store(false,std::memory_order_release);
        error_=-31;requestStop();retire();return false;
    }
    producerRunning_.store(true,std::memory_order_release);
    if(xTaskCreatePinnedToCore(producerEntry,"mfsk-adc",6144,this,3,nullptr,0)!=pdPASS){
        producerRunning_.store(false,std::memory_order_release);
        error_=-32;requestStop();return false;
    }
    BootDiagnostics::printf("[MFSK][START] internal=%u largest=%u runtime=%u",
        static_cast<unsigned>(heap_caps_get_free_size(caps)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(caps)),static_cast<unsigned>(sizeof(Data)));
    return true;
#else
    error_=-1;return false;
#endif
}
void DeviceService::requestStop(){
    stop_.store(true,std::memory_order_release);
    if(data_&&data_->epoch)data_->runtime.requestStop(data_->epoch);
}
bool DeviceService::retire(){
    if(!data_)return !running();
    if(!stop_.load(std::memory_order_acquire)||running())return false;
    if(data_->epoch){
        if(!data_->runtime.finishStop(data_->epoch))return false;
        data_->epoch=0;
    }
    // Only after both tasks have published their final resource access.
    // On driver deletion failure retain ownership and refuse radio return.
    if(!data_->producer.closeQuiescent()){error_=data_->producer.lastError();return false;}
#if defined(MFSK_DEVICE_AVAILABLE)
    const auto c=data_->producer.countersQuiescent();
    BootDiagnostics::printf("[MFSK][STOP] observed=%lu attempts=%lu missed=%lu timeout=%lu ambiguous=%lu dropped=%lu late_us=%lu read_us=%lu blocks=%lu adc_stack=%lu dsp_stack=%lu adc_error=%d duration_us=%lld",
        static_cast<unsigned long>(c.observed),static_cast<unsigned long>(c.attempts),
        static_cast<unsigned long>(c.missed),static_cast<unsigned long>(c.timeouts),
        static_cast<unsigned long>(c.ambiguous),static_cast<unsigned long>(c.dropped),
        static_cast<unsigned long>(c.maxStartLateUs),static_cast<unsigned long>(c.maxReadUs),
        static_cast<unsigned long>(data_->processedBlocks),static_cast<unsigned long>(data_->producerStack),
        static_cast<unsigned long>(data_->workerStack),data_->readError,static_cast<long long>(data_->endedUs>=data_->startedUs?data_->endedUs-data_->startedUs:0));
    data_->~Data();MemoryManager::deallocate(data_);data_=nullptr;
    // GPIO11 is now unregistered: Arduino analogRead/pinMode owns its normal
    // lazy attach path on the next legacy session. Never read a fake sample.
    return true;
#else
    return false;
#endif
}
bool DeviceService::snapshot(RxSnapshot& out){
    if(!data_||stop_.load(std::memory_order_acquire)||failed())return false;
    return data_->runtime.snapshot(data_->epoch,out);
}
#if defined(MFSK_DEVICE_AVAILABLE)
void DeviceService::producerEntry(void* p){static_cast<DeviceService*>(p)->producerTask();}
void DeviceService::workerEntry(void* p){static_cast<DeviceService*>(p)->workerTask();}
void DeviceService::producerTask(){
    Data& d=*data_;
    int64_t lastYield=esp_timer_get_time();
    while(!stop_.load(std::memory_order_acquire)){
        const auto result=d.producer.pump(d.runtime,d.epoch);
        if(result==CaptureStep::Fault||result==CaptureStep::Inactive){
            if(!stop_.load(std::memory_order_acquire))failed_.store(true,std::memory_order_release);
            stop_.store(true,std::memory_order_release);break;
        }
        // Periodic scheduler pause is a real missed-grid event, never a
        // rebase or repeated ADC conversion. No watchdog configuration change.
        const int64_t now=esp_timer_get_time();
        if(now-lastYield>=500000){vTaskDelay(1);lastYield=esp_timer_get_time();}
        else if(result==CaptureStep::Waiting||result==CaptureStep::Skipped)taskYIELD();
    }
    d.readError=d.producer.lastError();d.producer.stopQuiescent();d.endedUs=esp_timer_get_time();
    d.producerStack=uxTaskGetStackHighWaterMark(nullptr);
    producerRunning_.store(false,std::memory_order_release);
    // No access to service or Data after publishing retirement.
    vTaskDelete(nullptr);
}
void DeviceService::workerTask(){
    Data& d=*data_;
    unsigned burst=0;
    while(!stop_.load(std::memory_order_acquire)){
        if(d.runtime.processOne(d.epoch)){
            if(d.processedBlocks!=UINT32_MAX)++d.processedBlocks;
            if(++burst>=4){burst=0;vTaskDelay(1);}
        }else{burst=0;vTaskDelay(1);}
    }
    d.workerStack=uxTaskGetStackHighWaterMark(nullptr);
    workerRunning_.store(false,std::memory_order_release);
    vTaskDelete(nullptr);
}
#endif
}
