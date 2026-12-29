#pragma once
// Isolated SPSC transport for future 4-kHz MFSK worker. Not a capture
// subscription, task, lifecycle or real-time scheduling implementation.
#include "MfskTextSession.h"
#include <atomic>

namespace mfsk {
struct PcmBlock {
    static constexpr std::size_t kSamples=24;
    int16_t samples[kSamples]{};
    int64_t startUs=0; // source's observed timestamp, not a sample-clock proof
    bool gapBefore=false;
};

class PcmQueue {
public:
    static constexpr uint32_t kCapacity=16;
    static_assert((kCapacity&(kCapacity-1))==0,"power of two");
    static_assert(std::atomic<uint32_t>::is_always_lock_free,"bounded atomic indices");
    // Producer only. Never waits, allocates, performs DSP or overwrites
    // unread samples. Copies borrowed capture buffer before returning.
    bool tryPush(const int16_t* samples,std::size_t count,int64_t startUs,
                 bool sourceGap=false) {
        const auto w=write_.load(std::memory_order_relaxed);
        if(!samples||count!=PcmBlock::kSamples||
           uint32_t(w-read_.load(std::memory_order_acquire))>=kCapacity) {
            gapPending_=true;
            return false;
        }
        auto& dst=blocks_[w&(kCapacity-1)];
        std::memcpy(dst.samples,samples,sizeof(dst.samples));
        dst.startUs=startUs;
        dst.gapBefore=sourceGap||gapPending_;
        gapPending_=false;
        write_.store(w+1,std::memory_order_release);
        return true;
    }
    // Consumer only. Return an independent copy; producer may reuse slot
    // immediately after read-index publication, not before.
    bool tryPop(PcmBlock& out) {
        const auto r=read_.load(std::memory_order_relaxed);
        if(r==write_.load(std::memory_order_acquire))return false;
        out=blocks_[r&(kCapacity-1)];
        read_.store(r+1,std::memory_order_release);
        return true;
    }
    // Only with producer AND consumer proven quiescent, including any
    // snapshotted callback. unsubscribe() alone is not that guarantee.
    void resetQuiescent() {
        read_.store(0,std::memory_order_relaxed);
        write_.store(0,std::memory_order_relaxed);
        gapPending_=false;
    }
private:
    PcmBlock blocks_[kCapacity]{};
    std::atomic<uint32_t> write_{0},read_{0};
    bool gapPending_=false; // producer-owned
};

// Consumer-only boundary detector. Capture wall-time metadata is coarse,
// inferred from block completion; no fabricated samples or claim of
// per-sample continuity. Caller selects a tolerance based on measurements.
class PcmContinuity {
public:
    static constexpr uint64_t kBlockUs=6000; // 24 samples at 4000 Hz
    explicit PcmContinuity(uint32_t toleranceUs): toleranceUs_(toleranceUs) {}
    void reset() { seen_=false; }
    bool observe(const PcmBlock& block) {
        bool gap=block.gapBefore;
        if(seen_) {
            if(block.startUs<=previous_)gap=true;
            else {
                // Unsigned subtraction after signed-order check avoids
                // overflowing even on pathological wall-clock steps.
                const uint64_t delta=uint64_t(block.startUs)-uint64_t(previous_);
                const uint64_t error=delta>kBlockUs?delta-kBlockUs:kBlockUs-delta;
                if(error>toleranceUs_)gap=true;
            }
        }
        previous_=block.startUs;seen_=true;
        return gap;
    }
private:
    uint32_t toleranceUs_;
    int64_t previous_=0;
    bool seen_=false;
};

// Consumer only. At most one block per call, no sleeping/looping on empty.
// Scheduler, exclusive ownership, capture rate and shutdown are external
// requirements. The consumer must configure the session at exactly 4 kHz.
inline bool processOnePcmBlock(PcmQueue& queue,PcmContinuity& continuity,
                               TextSession& session) {
    PcmBlock block;
    if(!queue.tryPop(block))return false;
    if(continuity.observe(block))session.gap();
    for(const auto sample:block.samples)session.push(sample);
    return true;
}
}
