#pragma once
// Explicit, unused hardware adapter until a separate exclusive lifecycle is
// integrated. Single task owner, not ISR-safe. No ADC2 DMA, no global objects.
#include "MfskCaptureGrid.h"

namespace mfsk {
class Adc2OneShot {
public:
    static constexpr int kAudioGpio=11;
    Adc2OneShot()=default;
    Adc2OneShot(const Adc2OneShot&)=delete;
    Adc2OneShot& operator=(const Adc2OneShot&)=delete;
    // The controller MUST have proven all old capture/decoder/FFT workers
    // quiescent and joined and acquired exclusive ADC/radio ownership. Initial
    // device qualification is offline. Neither bool proves these conditions.
    // Cannot steal an Arduino-owned ADC unit, nor clear another pin/driver.
    bool openAfterExclusiveQuiescence(bool exclusive,bool wifiQuiesced);
    AdcObservation read();
    // The real monotonic tick, never a reconstructed PCM timestamp.
    static int64_t nowUs();
    // Controller may call this ONLY after the sole producer has joined.
    // If driver deletion fails, handle stays retained and reads remain disabled.
    bool closeQuiescent();
    bool ready() const {return configured_;}
    bool ownsUnit() const {return handle_!=nullptr;}
    int lastError() const {return error_;} // owner/quiescent only
private:
    void* handle_=nullptr;
    int channel_=0,error_=0;
    bool configured_=false;
};

// Bind independent scheduler to the real adapter and the worker's immutable
// epoch. No task creation or UI registration; caller owns timing and join.
class Adc2Producer {
public:
    bool openAfterExclusiveQuiescence(bool exclusive,bool wifiQuiesced,
                                      RxRuntime::Epoch epoch,CaptureLimits limits={});
    CaptureStep pump(RxRuntime& runtime,RxRuntime::Epoch epoch);
    void stopQuiescent(){grid_.stop();}
    bool closeQuiescent();
    bool ready() const {return adc_.ready()&&grid_.active();}
    bool ownsUnit() const {return adc_.ownsUnit();}
    int64_t nextDeadlineUs() const {return grid_.nextDeadlineUs();}
    int lastError() const {return adc_.lastError();}
    CaptureCounters countersQuiescent() const {return grid_.countersQuiescent();}
private:
    Adc2OneShot adc_;
    CaptureGrid grid_;
    RxRuntime::Epoch epoch_=0;
};
}
