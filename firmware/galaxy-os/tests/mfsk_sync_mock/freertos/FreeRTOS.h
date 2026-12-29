#pragma once
// Test-only FreeRTOS critical-section shape. Real mutexes synchronize host
// threads; failNextTry exercises an actual contended-queue return path.
// This is NOT a FreeRTOS timing model or a replacement for the SDK.
#include <mutex>
#include <atomic>
#include <cassert>
struct portMUX_TYPE {std::mutex mutex;};
#define portMUX_INITIALIZER_UNLOCKED {}
constexpr int portMUX_TRY_LOCK=0,pdPASS=1,pdFAIL=0;
namespace mfsk_sync_mock {
inline thread_local unsigned depth=0;
inline thread_local bool failNextTry=false;
inline std::atomic<unsigned> entered{0},exited{0},failedTry{0};
}
inline int portTRY_ENTER_CRITICAL(portMUX_TYPE* mux,int mode){
    using namespace mfsk_sync_mock;
    assert(mode==portMUX_TRY_LOCK&&!depth);
    if(failNextTry){failNextTry=false;++failedTry;return pdFAIL;}
    if(!mux->mutex.try_lock()){++failedTry;return pdFAIL;}
    ++depth;++entered;return pdPASS;
}
inline void portENTER_CRITICAL(portMUX_TYPE* mux){
    using namespace mfsk_sync_mock;
    assert(!depth);mux->mutex.lock();++depth;++entered;
}
inline void portEXIT_CRITICAL(portMUX_TYPE* mux){
    using namespace mfsk_sync_mock;
    assert(depth==1);--depth;++exited;mux->mutex.unlock();
}
