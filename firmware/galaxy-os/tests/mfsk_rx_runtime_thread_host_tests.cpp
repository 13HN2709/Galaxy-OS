// Actual producer/worker/control concurrency; no RF or target timing claim.
// g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -pthread ...
#include "../src/digital/mfsk/MfskRxRuntime.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
using namespace mfsk;

int main() {
    RxRuntime rx;
    std::atomic<RxRuntime::Epoch> epoch{0};
    std::atomic<bool> done{false};
    std::atomic<uint32_t> submitted{0},snapshots{0},stale{0};
    std::thread producer([&]{
        RxRuntime::Epoch previous=0;
        uint64_t index=0;
        while(!done.load(std::memory_order_acquire)) {
            const auto e=epoch.load(std::memory_order_acquire);
            if(!e){std::this_thread::yield();continue;}
            if(e!=previous){index=0;previous=e;}
            const unsigned missing=(e%2==0&&index&&index%37==0)?8:0;
            index+=missing;
            auto r=rx.submit(e,0,index,int64_t(index)*250,false,missing);
            ++index;
            if(r==InputResult::Inactive)++stale;
            else {assert(r!=InputResult::Invalid);++submitted;}
            if(index%17==0)std::this_thread::yield();
        }
    });
    std::thread worker([&]{
        RxSnapshot snap;
        while(!done.load(std::memory_order_acquire)) {
            const auto e=epoch.load(std::memory_order_acquire);
            if(!e){std::this_thread::yield();continue;}
            rx.processOne(e);
            if(rx.snapshot(e,snap)){
                assert(snap.epoch==e&&!snap.text[0]&&!snap.observedSymbols);++snapshots;
            }
            std::this_thread::yield();
        }
    });
    auto deadline=[](){return std::chrono::steady_clock::now()+std::chrono::seconds(5);};
    RxRuntime::Epoch prior=0;
    for(unsigned cycle=0;cycle<128;++cycle) {
        const auto e=rx.start(cycle%2?Mode::Mfsk16:Mode::Mfsk32,1500,20,1000,cycle%2!=0);
        assert(e>prior);
        RxSnapshot clean;
        // Worker and producer still know the previous epoch, which is
        // now closed. Their stale attempts cannot touch the new session.
        assert(rx.snapshot(e,clean)&&clean.epoch==e&&!clean.hasBlock&&!clean.text[0]);
        if(prior) {
            assert(rx.submit(prior,0,0,0)==InputResult::Inactive);
            assert(!rx.processOne(prior)&&!rx.snapshot(prior,clean));
        }
        const auto n=submitted.load(),s=snapshots.load();
        epoch.store(e,std::memory_order_release);
        const auto until=deadline();
        while(submitted.load()<n+200||snapshots.load()<s+2){
            assert(std::chrono::steady_clock::now()<until);std::this_thread::yield();
        }
        assert(rx.requestStop(e));
        assert(rx.submit(e,0,0,0)==InputResult::Inactive);
        const auto stopUntil=deadline();
        while(!rx.finishStop(e)){
            assert(std::chrono::steady_clock::now()<stopUntil);std::this_thread::yield();
        }
        assert(!rx.snapshot(e,clean)&&!rx.processOne(e));
        prior=e;
    }
    done.store(true,std::memory_order_release);producer.join();worker.join();
    assert(submitted.load()>=128*200&&snapshots.load()>=128*2);
    std::printf("MFSK runtime concurrency: 128 stopped/restarted epochs, %u admitted sample attempts, %u snapshots, %u rejected stale/closed attempts\n",submitted.load(),snapshots.load(),stale.load());
}
