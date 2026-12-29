#pragma once
// Host uses native lock-free C++ atomics. The actual Arduino/ESP-IDF
// toolchain does not promise that property for uint32_t. Use the supported
// SMP portMUX API on ESP targets; never remove a failed lock-free assertion
// and silently rely on an implementation that might use hidden locks.
#include <cstdint>
#include <atomic>
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM) || defined(MFSK_TEST_ESP_CRITICAL)
#include <freertos/FreeRTOS.h>
#define MFSK_USE_ESP_CRITICAL 1
#endif

namespace mfsk {
#if defined(MFSK_USE_ESP_CRITICAL)
// Task context only, no nesting, no SDK/ADC calls, no DSP, no allocations,
// callbacks or waits while held. Queue try-lock attempts do not spin.
// Control transitions and returning an already admitted epoch must complete;
// they use the SDK's short critical section (may contend on another core).
// This backend is deliberately NOT called lock-free or hard real-time.
class ShortCritical {
public:
    explicit ShortCritical(portMUX_TYPE& mux,bool tryOnly=false):mux_(mux) {
        if(tryOnly)held_=portTRY_ENTER_CRITICAL(&mux_,portMUX_TRY_LOCK)==pdPASS;
        else {portENTER_CRITICAL(&mux_);held_=true;}
    }
    ~ShortCritical(){if(held_)portEXIT_CRITICAL(&mux_);}
    ShortCritical(const ShortCritical&)=delete;
    ShortCritical& operator=(const ShortCritical&)=delete;
    explicit operator bool() const {return held_;}
private:
    portMUX_TYPE& mux_;
    bool held_=false;
};
#else
static_assert(std::atomic<uint32_t>::is_always_lock_free,
              "host backend requires lock-free 32-bit atomics");
#endif
}
