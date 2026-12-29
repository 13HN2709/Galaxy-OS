// Independent stress of the actual producer and consumer on two host threads.
// Build with g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -pthread.
#include "../src/digital/mfsk/MfskPcmQueue.h"
#include <cassert>
#include <cstdio>
#include <thread>
using namespace mfsk;
int main() {
    PcmQueue q;
    constexpr uint32_t attempts=500000;
    std::atomic<bool> done{false};
    uint32_t accepted=0,received=0;
    std::thread producer([&]{
        int16_t samples[PcmBlock::kSamples];
        for(uint32_t i=0;i<attempts;++i) {
            for(unsigned j=0;j<PcmBlock::kSamples;++j)
                samples[j]=int16_t((i*97u+j*37u)%30001u);
            accepted+=q.tryPush(samples,PcmBlock::kSamples,int64_t(i)*6000);
            if(i%31==0)std::this_thread::yield();
        }
        done.store(true,std::memory_order_release);
    });
    PcmBlock block;
    int64_t previous=-1;
    auto verify=[&]{
        const int64_t index=block.startUs/6000;
        assert(index>previous&&index<attempts&&block.startUs%6000==0);
        assert(block.gapBefore==(index!=previous+1));
        for(unsigned j=0;j<PcmBlock::kSamples;++j)
            assert(block.samples[j]==int16_t((uint32_t(index)*97u+j*37u)%30001u));
        previous=index;++received;
    };
    for(;;) {
        if(q.tryPop(block)){verify();continue;}
        if(done.load(std::memory_order_acquire)) {
            while(q.tryPop(block))verify();
            break;
        }
        std::this_thread::yield();
    }
    producer.join();
    assert(received==accepted&&received>0);
    std::printf("MFSK SPSC concurrent: %u accepted of %u attempted, %u ordered copies, gap markers match\n",accepted,attempts,received);
}
