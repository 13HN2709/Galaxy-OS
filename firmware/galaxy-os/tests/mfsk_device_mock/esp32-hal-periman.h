#pragma once
#include <cstdint>
enum peripheral_bus_type_t {ESP32_BUS_TYPE_INIT,ESP32_BUS_TYPE_GPIO,ESP32_BUS_TYPE_ADC_ONESHOT,ESP32_BUS_TYPE_ADC_CONT,ESP32_BUS_TYPE_OTHER};
namespace mock_device {
inline peripheral_bus_type_t buses[21]{};
inline unsigned clears=0;
inline bool clearOk=true;
}
inline peripheral_bus_type_t perimanGetPinBusType(uint8_t pin){return mock_device::buses[pin];}
inline bool perimanClearPinBus(uint8_t pin){
    ++mock_device::clears;
    if(!mock_device::clearOk)return false;
    mock_device::buses[pin]=ESP32_BUS_TYPE_INIT;return true;
}
