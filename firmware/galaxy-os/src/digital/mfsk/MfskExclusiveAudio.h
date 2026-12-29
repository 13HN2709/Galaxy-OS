#pragma once
#include <cstdint>
namespace mfsk {
// Exact ESP32-S3 ADC2 pins (GPIO11..20). Only GPIO11 belongs to the
// existing ATS audio path. Never clear another pin or a foreign bus.
enum class PinBus : uint8_t { Unattached, Gpio, OneShot, Continuous, Other };
enum class HandoffResult : uint8_t { Ready, NotExclusive, ForeignBus, OtherAdcOwner, DetachFailed };
template<class Bus,class Clear>
HandoffResult releaseLegacyAudio(bool exclusive,bool offline,Bus bus,Clear clear) {
    if(!exclusive||!offline)return HandoffResult::NotExclusive;
    const auto audio=bus(11);
    if(audio!=PinBus::Unattached&&audio!=PinBus::Gpio&&audio!=PinBus::OneShot)
        return HandoffResult::ForeignBus;
    for(int pin=12;pin<=20;++pin) {
        const auto kind=bus(pin);
        if(kind==PinBus::OneShot||kind==PinBus::Continuous)
            return HandoffResult::OtherAdcOwner;
    }
    if(audio!=PinBus::Unattached&&(!clear(11)||bus(11)!=PinBus::Unattached))
        return HandoffResult::DetachFailed;
    return HandoffResult::Ready;
}
}
