#pragma once
// Isolated SPSC transport for future 4-kHz MFSK worker. Not a capture
// subscription, task, lifecycle or real-time scheduling implementation.
#include "MfskTextSession.h"
#include "MfskSyncBackend.h"

namespace mfsk {
struct PcmBlock {
    static constexpr std::size_t kSamples=24;
    int16_t samples[kSamples]{};
    int64_t startUs=0; // source's observed timestamp, not a sample-clock proof
    bool gapBefore=false;
    // Optional real source-grid metadata. Each sample remains an actual
    // observation. A missing count belongs immediately BEFORE that sample.
    // startUs/endUs and first/lastSequence refer only to actual observations.
    bool gridKnown=false;
    uint8_t missingBefore[kSamples]{};
    uint64_t firstSequence=0,lastSequence=0;
    int64_t endUs=0;
};

class PcmQueue {
public:
    PcmQueue()=default;
    PcmQueue(const PcmQueue&)=delete;
    PcmQueue& operator=(const PcmQueue&)=delete;
    static constexpr uint32_t kCapacity=16;
    static_assert((kCapacity&(kCapacity-1))==0,"power of two");
    // Producer only. Single attempt, never spin-waits, allocates, performs DSP or overwrites
    // unread samples. Copies borrowed capture buffer before returning.
    bool tryPush(const int16_t* samples,std::size_t count,int64_t startUs,
                 bool sourceGap=false) {
        if(!samples||count!=PcmBlock::kSamples){gapPending_=true;return false;}
        PcmBlock block;
        std::memcpy(block.samples,samples,sizeof(block.samples));
        block.startUs=startUs;block.gapBefore=sourceGap;
        return tryPushBlock(block);
    }
    // Producer-only, copies actual observations and qualified grid metadata.
    // A malformed or dropped block is always an UNKNOWN discontinuity.
    bool tryPushGrid(const PcmBlock& block,uint32_t sampleToleranceUs=125) {
        if(sampleToleranceUs>125||!block.gridKnown||block.startUs<0||block.endUs<=block.startUs) {
            gapPending_=true;return false;
        }
        uint64_t advance=PcmBlock::kSamples-1;
        for(std::size_t i=0;i<PcmBlock::kSamples;++i) {
            if(block.missingBefore[i]>8){gapPending_=true;return false;}
            if(i)advance+=block.missingBefore[i];
        }
        // An aggregate check is only an additional sanity bound: individual
        // timestamp/index qualification belongs to the source assembler.
        const uint64_t dt=uint64_t(block.endUs)-uint64_t(block.startUs);
        const uint64_t expected=advance*250u;
        const uint64_t error=dt>expected?dt-expected:expected-dt;
        if(block.lastSequence-block.firstSequence!=advance||
           error>uint64_t(sampleToleranceUs)*(PcmBlock::kSamples-1)) {
            gapPending_=true;return false;
        }
        return tryPushBlock(block);
    }
    // Consumer only. Return an independent copy; producer may reuse slot
    // immediately after read-index publication, not before.
    bool tryPop(PcmBlock& out) {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_,true);
        if(!guard||read_==write_)return false; // contended is not necessarily empty
        out=blocks_[read_&(kCapacity-1)];
        ++read_;
#else
        const auto r=read_.load(std::memory_order_relaxed);
        if(r==write_.load(std::memory_order_acquire))return false;
        out=blocks_[r&(kCapacity-1)];
        read_.store(r+1,std::memory_order_release);
#endif
        return true;
    }
    // Only with producer AND consumer proven quiescent, including any
    // snapshotted callback. unsubscribe() alone is not that guarantee.
    void resetQuiescent() {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_); // caller has proven both sides idle
        read_=write_=0;
#else
        read_.store(0,std::memory_order_relaxed);
        write_.store(0,std::memory_order_relaxed);
#endif
        gapPending_=false;
    }
private:
    bool tryPushBlock(const PcmBlock& block) {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_,true);
        if(!guard||uint32_t(write_-read_)>=kCapacity) {
            gapPending_=true;return false; // producer-owned, even without guard
        }
        auto& dst=blocks_[write_&(kCapacity-1)];
        dst=block;dst.gapBefore=block.gapBefore||gapPending_;
        gapPending_=false;
        ++write_;
#else
        const auto w=write_.load(std::memory_order_relaxed);
        if(uint32_t(w-read_.load(std::memory_order_acquire))>=kCapacity) {
            gapPending_=true;return false;
        }
        auto& dst=blocks_[w&(kCapacity-1)];
        dst=block;dst.gapBefore=block.gapBefore||gapPending_;
        gapPending_=false;
        write_.store(w+1,std::memory_order_release);
#endif
        return true;
    }
    PcmBlock blocks_[kCapacity]{};
#if defined(MFSK_USE_ESP_CRITICAL)
    portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
    uint32_t write_=0,read_=0; // accessed only in the same critical section
#else
    std::atomic<uint32_t> write_{0},read_{0};
#endif
    bool gapPending_=false; // producer-owned
};

// Consumer-only boundary detector. Capture wall-time metadata is coarse,
// inferred from block completion; no fabricated samples or claim of
// per-sample continuity. Caller selects a tolerance based on measurements.
class PcmContinuity {
public:
    static constexpr uint64_t kBlockUs=6000; // 24 samples at 4000 Hz
    explicit PcmContinuity(uint32_t toleranceUs,uint32_t sampleToleranceUs=0):
        toleranceUs_(toleranceUs),sampleToleranceUs_(sampleToleranceUs) {}
    void reset() { seen_=false; }
    bool observe(const PcmBlock& block) {
        bool gap=block.gapBefore||(!seen_&&block.gridKnown&&block.missingBefore[0]);
        if(seen_) {
            if(previousGrid_!=block.gridKnown)gap=true;
            else if(block.gridKnown) {
                const uint64_t advance=1u+block.missingBefore[0];
                if(block.firstSequence-previousSequence_!=advance||
                   block.startUs<=previousEnd_)gap=true;
                else {
                    const uint64_t dt=uint64_t(block.startUs)-uint64_t(previousEnd_);
                    const uint64_t expected=advance*250u;
                    const uint64_t error=dt>expected?dt-expected:expected-dt;
                    if(error>sampleToleranceUs_)gap=true;
                }
            } else if(block.startUs<=previous_)gap=true;
            else {
                const uint64_t delta=uint64_t(block.startUs)-uint64_t(previous_);
                const uint64_t error=delta>kBlockUs?delta-kBlockUs:kBlockUs-delta;
                if(error>toleranceUs_)gap=true;
            }
        }
        previous_=block.startUs;previousEnd_=block.endUs;
        previousSequence_=block.lastSequence;previousGrid_=block.gridKnown;seen_=true;
        return gap;
    }
private:
    uint32_t toleranceUs_,sampleToleranceUs_;
    int64_t previous_=0,previousEnd_=0;
    uint64_t previousSequence_=0;
    bool seen_=false,previousGrid_=false;
};

// A discontinuity must never be downgraded into known missing positions.
// In particular, discard the first gap count after a lost block/rebase;
// internal counts still describe their original observed neighbors.
inline void feedPcmBlock(const PcmBlock& block,PcmContinuity& continuity,
                         TextSession& session) {
    const bool reset=continuity.observe(block);
    if(reset)session.gap();
    for(std::size_t i=0;i<PcmBlock::kSamples;++i) {
        if(block.gridKnown&&block.missingBefore[i]&&(i||!reset))
            session.missingSamples(block.missingBefore[i]);
        session.push(block.samples[i]);
    }
}

// Consumer only. At most one block per call, no sleeping/looping on empty.
// Scheduler, exclusive ownership, capture rate and shutdown are external
// requirements. The consumer must configure the session at exactly 4 kHz.
inline bool processOnePcmBlock(PcmQueue& queue,PcmContinuity& continuity,
                               TextSession& session) {
    PcmBlock block;
    if(!queue.tryPop(block))return false;
    feedPcmBlock(block,continuity,session);
    return true;
}
}
