#pragma once
#include "MfskAdc2OneShot.h"
#include <atomic>
namespace mfsk {
// Main-loop-only controller. Call enter only while all other radio/audio
// owners are excluded and retired; keep that reservation until retire succeeds.
// Sole producer and sole DSP task, neither has authority over the radio.
class DeviceService {
public:
    bool enter(Mode mode,bool exclusive,bool wifiOff);
    void requestStop();
    bool retire();
    bool failed()const{return failed_.load(std::memory_order_acquire);}
    bool running()const{return producerRunning_.load(std::memory_order_acquire)||workerRunning_.load(std::memory_order_acquire);}
    bool snapshot(RxSnapshot& out);
    bool ownsResources()const{return data_!=nullptr;}
    int error()const{return error_;}
private:
    struct Data {
        RxRuntime runtime;
        Adc2Producer producer;
        RxRuntime::Epoch epoch=0;
        uint32_t producerStack=0,workerStack=0;
        uint32_t processedBlocks=0;
        int readError=0;
        int64_t startedUs=0,endedUs=0;
    };
    Data* data_=nullptr;
    std::atomic<bool> stop_{true},failed_{false},producerRunning_{false},workerRunning_{false};
    int error_=0;
    static void producerEntry(void*);
    static void workerEntry(void*);
    void producerTask();
    void workerTask();
};
}
