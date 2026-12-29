#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class AudioCaptureService {
public:
  static constexpr uint8_t kPin = 11;
  static constexpr uint32_t kSampleRate = 4000;
  static constexpr size_t kBlockSamples = 24;
  using Consumer = void (*)(void* context, const int16_t* samples, size_t count, int64_t utcStartMicros);

  bool begin();
  bool subscribe(void* context, Consumer consumer);
  void unsubscribe(void* context);
  bool running() const { return taskRunning_; }
  // Read-only admission check for a distinct ADC2 owner. No change to
  // subscription, capture, sampling or the old worker shutdown path.
  bool retiredForExclusiveAdc() {
    if (!initialized_) return !taskHandle_ && !taskRunning_;
    if (!lifecycleMutex_ || xSemaphoreTake(lifecycleMutex_, 0) != pdTRUE) return false;
    bool idle = !taskHandle_ && !taskRunning_;
    for (const auto& subscriber : subscribers_) if (subscriber.context || subscriber.consumer) idle = false;
    xSemaphoreGive(lifecycleMutex_);
    return idle;
  }

private:
  struct Subscriber { void* context = nullptr; Consumer consumer = nullptr; };
  static constexpr size_t kMaxSubscribers = 4;
  static void taskEntry(void* arg);
  void sampleTask();
  size_t snapshotSubscribers(Subscriber* out, size_t capacity);

  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  Subscriber subscribers_[kMaxSubscribers]{};
  bool initialized_ = false;
  SemaphoreHandle_t lifecycleMutex_ = nullptr;
  TaskHandle_t taskHandle_ = nullptr;
  volatile bool taskRunning_ = false;
};

// One capture task shared by all subscriber-based digital decoders.
AudioCaptureService& sharedAudioCapture();
