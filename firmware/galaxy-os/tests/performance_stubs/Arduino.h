#pragma once
#include <stdint.h>
inline uint32_t hostMillis=0,hostCpuMHz=80,hostCpuChanges=0;
inline uint32_t millis(){return hostMillis;}
inline uint32_t getCpuFrequencyMhz(){return hostCpuMHz;}
inline bool setCpuFrequencyMhz(uint32_t mhz){hostCpuMHz=mhz;++hostCpuChanges;return true;}
struct HostSerial {template<class... Args> void printf(const char*,Args...){}};
inline HostSerial Serial;
