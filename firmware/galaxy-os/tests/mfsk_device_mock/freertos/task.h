#pragma once
#include <cassert>
#include <cstdint>
#include <atomic>
#include <thread>
#include <freertos/FreeRTOS.h>
namespace mock_device {
struct Task{void(*entry)(void*)=nullptr;void* arg=nullptr;};
inline Task tasks[2]{};
inline unsigned creates=0,failAt=0;
inline std::atomic<unsigned> deletes{0},pauses{0};
inline void(*pauseHook)()=nullptr;
inline void run(unsigned core){assert(core<2&&tasks[core].entry);const auto t=tasks[core];tasks[core]={};t.entry(t.arg);}
}
inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*,uint32_t stack,void* arg,unsigned priority,void*,int core){
    using namespace mock_device;
    assert(core>=0&&core<=1&&!tasks[core].entry&&stack==6144&&priority==(core?1u:3u));
    if(++creates==failAt)return pdFAIL;
    tasks[core]={f,arg};return pdPASS;
}
inline void vTaskDelay(unsigned){++mock_device::pauses;if(mock_device::pauseHook)mock_device::pauseHook();std::this_thread::yield();}
inline void taskYIELD(){vTaskDelay(1);}
inline unsigned uxTaskGetStackHighWaterMark(void*){return 321;}
inline void vTaskDelete(void*){++mock_device::deletes;}
