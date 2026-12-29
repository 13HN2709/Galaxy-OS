#include "MfskAdc2OneShot.h"
#if defined(ARDUINO_ARCH_ESP32)
#include <sdkconfig.h>
#endif
#if defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(LILYGO_SI473X)
#include <esp_adc/adc_oneshot.h>
#include <esp_timer.h>
#define MFSK_ADCs3_AVAILABLE 1
#endif

namespace mfsk {
bool Adc2OneShot::openAfterExclusiveQuiescence(bool exclusive,bool wifiQuiesced) {
    if(handle_||!exclusive||!wifiQuiesced)return false;
#if defined(MFSK_ADCs3_AVAILABLE)
    adc_unit_t unit;
    adc_channel_t channel;
    error_=adc_oneshot_io_to_channel(kAudioGpio,&unit,&channel);
    if(error_!=ESP_OK)return false;
    if(unit!=ADC_UNIT_2){error_=ESP_ERR_INVALID_ARG;return false;}
    adc_oneshot_unit_init_cfg_t config{};
    config.unit_id=ADC_UNIT_2;
    config.ulp_mode=ADC_ULP_MODE_DISABLE;
    adc_oneshot_unit_handle_t acquired=nullptr;
    error_=adc_oneshot_new_unit(&config,&acquired);
    if(error_!=ESP_OK)return false; // e.g. Arduino already owns the unit
    if(!acquired){error_=ESP_ERR_INVALID_STATE;return false;}
    handle_=acquired;channel_=static_cast<int>(channel);
    adc_oneshot_chan_cfg_t channelConfig{};
    channelConfig.bitwidth=ADC_BITWIDTH_12;
    channelConfig.atten=ADC_ATTEN_DB_12;
    error_=adc_oneshot_config_channel(acquired,channel,&channelConfig);
    if(error_!=ESP_OK) {
        const int originalError=error_;
        if(closeQuiescent())error_=originalError;
        return false;
    }
    configured_=true;return true;
#else
    error_=-1;return false; // includes non-ATS profiles
#endif
}
int64_t Adc2OneShot::nowUs() {
#if defined(MFSK_ADCs3_AVAILABLE)
    return esp_timer_get_time();
#else
    return -1;
#endif
}
AdcObservation Adc2OneShot::read() {
    AdcObservation out;
    if(!configured_||!handle_)return out;
#if defined(MFSK_ADCs3_AVAILABLE)
    int raw=-1;
    out.startedUs=esp_timer_get_time();
    error_=adc_oneshot_read(static_cast<adc_oneshot_unit_handle_t>(handle_),
                           static_cast<adc_channel_t>(channel_),&raw);
    out.finishedUs=esp_timer_get_time();
    if(error_==ESP_ERR_TIMEOUT)out.status=AdcReadStatus::Timeout;
    else if(error_==ESP_OK&&raw>=0&&raw<=4095) {
        out.pcm=static_cast<int16_t>(raw-2048);
        out.status=AdcReadStatus::Observed;
    } else if(error_==ESP_OK)error_=ESP_ERR_INVALID_RESPONSE;
#endif
    return out;
}
bool Adc2OneShot::closeQuiescent() {
    configured_=false;
    if(!handle_)return true;
#if defined(MFSK_ADCs3_AVAILABLE)
    error_=adc_oneshot_del_unit(static_cast<adc_oneshot_unit_handle_t>(handle_));
    if(error_!=ESP_OK)return false;
    handle_=nullptr;channel_=0;return true;
#else
    return false;
#endif
}

bool Adc2Producer::openAfterExclusiveQuiescence(bool exclusive,bool wifiQuiesced,
                                               RxRuntime::Epoch epoch,CaptureLimits limits) {
    if(grid_.active()||!epoch||epoch>EpochGate::kMaxEpoch||!CaptureGrid::validLimits(limits)||
       !adc_.openAfterExclusiveQuiescence(exclusive,wifiQuiesced))return false;
    const int64_t first=Adc2OneShot::nowUs();
    if(!grid_.start(first,limits)){
        adc_.closeQuiescent();return false;
    }
    epoch_=epoch;return true;
}
CaptureStep Adc2Producer::pump(RxRuntime& runtime,RxRuntime::Epoch epoch) {
    if(epoch!=epoch_||!adc_.ready()||!grid_.active())return CaptureStep::Inactive;
    return grid_.poll(Adc2OneShot::nowUs(),[this]{return adc_.read();},
        [&](int16_t sample,uint64_t sequence,int64_t stamp,bool gap,unsigned missing){
            return runtime.submit(epoch_,sample,sequence,stamp,gap,missing);
        });
}
bool Adc2Producer::closeQuiescent() {
    grid_.stop();epoch_=0;return adc_.closeQuiescent();
}
}
