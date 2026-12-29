// Test the actual target service against deterministic SDK call doubles.
// No target timing, hardware or FreeRTOS scheduling claim.
#include "../src/digital/mfsk/MfskSession.h"
#include "../src/digital/mfsk/MfskExclusiveAudio.h"
#include "esp32-hal-periman.h"
#include "esp_heap_caps.h"
#include "esp_adc/adc_oneshot.h"
#include "freertos/task.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <thread>

namespace {unsigned allocations=0,frees=0;mfsk::DeviceService* current=nullptr;}
namespace MemoryManager {
void* allocate(size_t n,uint32_t,const char*){++allocations;return std::malloc(n);}
void deallocate(void* p){++frees;std::free(p);}
}
namespace BootDiagnostics {void printf(const char*,...){}}
static void stopAfterPause(){if(mock_device::pauses>=50)current->requestStop();}
static void reset(){
    using namespace mock_device;
    assert(!tasks[0].entry&&!tasks[1].entry);
    std::memset(buses,0,sizeof(buses));clears=0;clearOk=true;
    heapFree=160000;heapLargest=100000;
    creates=failAt=0;deletes.store(0);pauses.store(0);pauseHook=nullptr;mock_adc::s={};
}
int main(){
    using namespace mfsk;using namespace mock_device;
    unsigned scenarios=0;
    DeviceService d;current=&d;
    // No side effects on unsupported prerequisites.
    reset();assert(!d.enter(Mode::Mfsk16,false,true)&&!d.enter(Mode::Mfsk16,true,false)&&
        !d.enter(Mode::Mfsk64,true,true)&&!creates&&!clears&&!allocations);++scenarios;
    heapFree=1000;assert(!d.enter(Mode::Mfsk16,true,true)&&!d.ownsResources()&&!creates);++scenarios;
    reset();buses[11]=ESP32_BUS_TYPE_OTHER;
    assert(!d.enter(Mode::Mfsk16,true,true)&&!clears&&!mock_adc::s.opens&&!d.ownsResources());++scenarios;
    reset();buses[11]=ESP32_BUS_TYPE_ADC_ONESHOT;buses[20]=ESP32_BUS_TYPE_ADC_CONT;
    assert(!d.enter(Mode::Mfsk16,true,true)&&!clears&&!mock_adc::s.opens&&!d.ownsResources());++scenarios;
    reset();buses[11]=ESP32_BUS_TYPE_ADC_ONESHOT;clearOk=false;
    assert(!d.enter(Mode::Mfsk16,true,true)&&clears==1&&!mock_adc::s.opens&&!d.ownsResources());++scenarios;
    reset();buses[11]=ESP32_BUS_TYPE_GPIO;mock_adc::s.openError=ESP_ERR_NOT_FOUND;
    assert(!d.enter(Mode::Mfsk16,true,true)&&clears==1&&!d.ownsResources()&&!creates);++scenarios;
    reset();mock_adc::s.configError=ESP_ERR_INVALID_ARG;mock_adc::s.closeError=ESP_ERR_INVALID_STATE;
    assert(!d.enter(Mode::Mfsk16,true,true)&&d.ownsResources()&&!d.running()&&!d.retire());
    mock_adc::s.closeError=ESP_OK;assert(d.retire()&&!d.ownsResources());++scenarios;
    reset();failAt=1;assert(!d.enter(Mode::Mfsk16,true,true)&&!d.ownsResources()&&!d.running()&&!mock_adc::s.acquired);++scenarios;
    reset();failAt=2;assert(!d.enter(Mode::Mfsk16,true,true)&&d.ownsResources()&&d.running()&&!d.retire());
    run(1);assert(!d.running()&&d.retire()&&!mock_adc::s.acquired&&deletes==1);++scenarios;
    reset();buses[11]=ESP32_BUS_TYPE_ADC_ONESHOT;
    assert(d.enter(Mode::Mfsk32,true,true)&&d.running()&&clears==1&&mock_adc::s.acquired);
    assert(!d.retire()&&!d.enter(Mode::Mfsk16,true,true));
    pauseHook=stopAfterPause;run(0);
    assert(mock_adc::s.reads>0&&d.running()&&!d.retire());
    run(1);
    assert(!d.running()&&deletes==2&&mock_adc::s.acquired);
    mock_adc::s.closeError=ESP_ERR_INVALID_STATE;
    assert(!d.retire()&&d.ownsResources()&&mock_adc::s.acquired);
    mock_adc::s.closeError=ESP_OK;
    assert(d.retire()&&!d.ownsResources()&&!mock_adc::s.acquired);++scenarios;
    reset();assert(d.enter(Mode::Mfsk16,true,true));
    mock_adc::s.readError=ESP_ERR_INVALID_STATE;run(0);
    assert(d.failed()&&d.running()&&!d.retire());
    d.requestStop();run(1);assert(d.retire()&&!d.running());++scenarios;

    // Real controller contract: timeout, no USB, no premature start,
    // successful start, stale snapshot, closing while either worker alive,
    // retained failed delete and explicit retry.
    reset();Session session;
    assert(session.begin(Mode::Mfsk16,7000,0,false,0)&&session.view().failure==Failure::TuneUsb);
    session.close(d);assert(session.tick(d,false,false,false,1,1)&&!session.active());++scenarios;
    assert(session.begin(Mode::Mfsk16,7000,0,true,0));assert(!session.tick(d,false,true,true,14999,0)&&!creates);
    assert(!session.tick(d,false,true,true,15000,0)&&session.view().failure==Failure::Busy&&!creates);
    session.close(d);assert(session.tick(d,false,false,false,15001,0));++scenarios;
    reset();assert(session.begin(Mode::Mfsk32,7000,0,true,100));
    assert(!session.tick(d,true,false,true,101,0)&&!creates);
    assert(!session.tick(d,true,true,true,102,0)&&session.view().stage==Stage::Receiving&&creates==2);
    assert(!session.tick(d,true,true,true,300,800000)&&!session.view().fresh);
    session.close(d);assert(!session.tick(d,true,true,true,301,0));
    run(0);assert(!session.tick(d,true,true,true,302,0));run(1);
    mock_adc::s.closeError=ESP_ERR_INVALID_STATE;
    assert(!session.tick(d,true,true,true,303,0)&&session.view().failure==Failure::Restore&&session.active());
    mock_adc::s.closeError=ESP_OK;session.close(d);
    assert(session.tick(d,true,true,true,304,0)&&!session.active()&&!d.ownsResources());++scenarios;
    // Genuine concurrent host execution of both production task bodies,
    // with an artificial monotonic ADC clock and SDK calls. The decoder
    // must actually consume a block and publish a coherent blank snapshot.
    for(unsigned iteration=0;iteration<10;++iteration){
        reset();assert(d.enter(iteration%2?Mode::Mfsk16:Mode::Mfsk32,true,true));
        std::thread producer([]{run(0);}),worker([]{run(1);});
        RxSnapshot snap{};bool sawBlock=false;
        const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(std::chrono::steady_clock::now()<limit&&!sawBlock){
            if(d.snapshot(snap)&&snap.hasBlock){
                assert(!snap.text[0]&&snap.state!=TextState::Receiving);
                sawBlock=true;
            }
            std::this_thread::yield();
        }
        d.requestStop();producer.join();worker.join();
        assert(sawBlock&&mock_adc::s.reads>=24&&deletes==2&&d.retire()&&!d.ownsResources());
        ++scenarios;
    }
    reset();assert(session.begin(Mode::Mfsk16,7000,0,true,0));
    session.tick(d,true,true,true,1,0);assert(session.view().stage==Stage::Receiving);
    session.tick(d,false,true,true,2,0);assert(session.view().stage==Stage::Error&&session.active());
    session.close(d);run(0);run(1);assert(session.tick(d,false,true,true,3,0));++scenarios;
    assert(allocations==frees&&!mock_adc::s.badArgument);
    std::printf("MFSK lifecycle: %u scenarios, %u allocations and %u frees; all passed\n",scenarios,allocations,frees);
}
