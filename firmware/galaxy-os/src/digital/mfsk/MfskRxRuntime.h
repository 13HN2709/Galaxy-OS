#pragma once
// Platform-neutral, receive-only MFSK16/32 worker contract. No task creation,
// GPIO/ADC access, AudioCapture subscription, radio/slot control or UI.
#include "MfskPcmQueue.h"

namespace mfsk {
// The controller alone opens/closes. A captured epoch is immutable for a
// producer/worker call. A stale call cannot enter a newer epoch. Closing
// rejects new entries but lets the one already admitted finish; reset only
// after closedAndIdle() is true. Object lifetime must still outlive callbacks.
class EpochGate {
public:
    EpochGate()=default;
    EpochGate(const EpochGate&)=delete;
    EpochGate& operator=(const EpochGate&)=delete;
    using Epoch=uint32_t;
    static constexpr Epoch kMaxEpoch=UINT32_MAX>>2;
    bool open(Epoch epoch) {
        if(!epoch||epoch>kMaxEpoch)return false;
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_);
        if((state_&(kBusy|kClosed))!=kClosed)return false;
        state_=epoch<<2;
#else
        if(!closedAndIdle())return false;
        state_.store(epoch<<2,std::memory_order_release);
#endif
        return true;
    }
    bool tryEnter(Epoch epoch) {
        if(!epoch||epoch>kMaxEpoch)return false;
        uint32_t expected=epoch<<2;
#if defined(MFSK_USE_ESP_CRITICAL)
        // Serialise only the single state word, not the admitted operation.
        // Unlike the queue's try-lock this cannot generate false "inactive"
        // on transient contention: a producer interprets false as closed.
        ShortCritical guard(mux_);
        if(state_!=expected)return false;
        state_=expected|kBusy;return true;
#else
        return state_.compare_exchange_strong(expected,expected|kBusy,
                   std::memory_order_acq_rel,std::memory_order_relaxed);
#endif
    }
    void leave() {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_);state_&=~kBusy;
#else
        state_.fetch_and(~kBusy,std::memory_order_release);
#endif
    }
    void close() {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_);state_|=kClosed;
#else
        state_.fetch_or(kClosed,std::memory_order_acq_rel);
#endif
    }
    bool closedAndIdle() const {
#if defined(MFSK_USE_ESP_CRITICAL)
        ShortCritical guard(mux_);return (state_&(kBusy|kClosed))==kClosed;
#else
        return (state_.load(std::memory_order_acquire)&(kBusy|kClosed))==kClosed;
#endif
    }
private:
    static constexpr uint32_t kClosed=1,kBusy=2;
#if defined(MFSK_USE_ESP_CRITICAL)
    mutable portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
    uint32_t state_=kClosed;
#else
    std::atomic<uint32_t> state_{kClosed};
#endif
};

enum class InputResult : uint8_t { Inactive, Invalid, Buffered, Queued, Dropped };

// The new capture adapter must give each actual ADC sample its observed
// monotonic time and advancing source index. It must not synthesize times
// for unknown continuity or fill missing samples. Explicit discontinuity
// may rebase the index/time. This detects indicated discontinuities only.
class PcmAssembler {
public:
    static constexpr uint64_t kPeriodUs=250; // 4 kHz
    static constexpr uint32_t kMaxToleranceUs=125;
    bool configureQuiescent(uint32_t toleranceUs,bool allowKnownGaps=false) {
        if(toleranceUs>kMaxToleranceUs)return false;
        toleranceUs_=toleranceUs;allowKnownGaps_=allowKnownGaps;
        count_=0;seen_=false;gapPending_=false;
        return true;
    }
    InputResult push(PcmQueue& queue,int16_t sample,uint64_t sequence,
                     int64_t stampUs,bool sourceGap=false,unsigned knownMissingBefore=0) {
        if(sourceGap){boundary();seen_=false;}
        if(stampUs<0){boundary();return InputResult::Invalid;}
        unsigned qualifiedMissing=0;
        if(seen_) {
            const uint64_t advance=sequence-lastSequence_;
            // Do not feed stale/duplicate observations. A real rebase
            // requires an explicit sourceGap from the new capture adapter.
            if(!advance||advance>(UINT64_MAX>>1)||stampUs<=lastStamp_) {
                boundary();return InputResult::Invalid;
            }
            const uint64_t dt=uint64_t(stampUs)-uint64_t(lastStamp_);
            // The producer must explicitly certify exact scheduled missing
            // positions. Sequence and actual monotonic time must agree;
            // wall-clock delay alone can NEVER create this metadata.
            const bool declared=allowKnownGaps_&&knownMissingBefore<=8&&
                advance==uint64_t(knownMissingBefore)+1;
            const uint64_t expected=declared?advance*kPeriodUs:kPeriodUs;
            const uint64_t error=dt>expected?dt-expected:expected-dt;
            if(declared&&error<=toleranceUs_)qualifiedMissing=knownMissingBefore;
            else if(advance!=1||error>toleranceUs_||knownMissingBefore)boundary();
        } else if(knownMissingBefore)boundary(); // no observed predecessor
        seen_=true;lastSequence_=sequence;lastStamp_=stampUs;
        if(!count_) {
            block_.startUs=stampUs;block_.firstSequence=sequence;
            if(gapPending_)qualifiedMissing=0;
        }
        block_.samples[count_]=sample;
        block_.missingBefore[count_++]=uint8_t(qualifiedMissing);
        if(count_!=PcmBlock::kSamples)return InputResult::Buffered;
        block_.lastSequence=sequence;block_.endUs=stampUs;
        block_.gapBefore=gapPending_;block_.gridKnown=allowKnownGaps_;
        const bool ok=allowKnownGaps_?queue.tryPushGrid(block_,toleranceUs_):
            queue.tryPush(block_.samples,count_,block_.startUs,gapPending_);
        count_=0;gapPending_=false; // queue retains its own overflow marker
        return ok?InputResult::Queued:InputResult::Dropped;
    }
private:
    void boundary() { count_=0;gapPending_=true; }
    PcmBlock block_{};
    uint64_t lastSequence_=0;
    int64_t lastStamp_=0;
    std::size_t count_=0;
    uint32_t toleranceUs_=0;
    bool allowKnownGaps_=false;
    bool seen_=false,gapPending_=false;
};

struct RxSnapshot {
    EpochGate::Epoch epoch=0;
    TextState state=TextState::Idle;
    uint32_t losses=0,acquisitions=0,revision=0,observedSymbols=0;
    float centerHz=0.0f;
    // Last processed block's first actual observation, not an RF lock or
    // valid-text guarantee. UI must check epoch and freshness.
    int64_t lastBlockStartUs=0;
    bool hasBlock=false;
    char text[TextOutput::kCapacity+1]{};
};

class RxRuntime {
public:
    using Epoch=EpochGate::Epoch;
    // Control methods are serialized by the caller. A single exclusive
    // hardware RX owner must already be established before start.
    // 4-kHz text modes only; no automatic mode selection or image resume.
    // Opt-in only for an adapter that independently knows missing raster
    // positions. Legacy/default remains strict full-discontinuity reset.
    Epoch start(Mode mode,float centerHz,uint32_t sampleToleranceUs,
                uint32_t blockToleranceUs,bool allowKnownGaps=false) {
        if(active_||epoch_==EpochGate::kMaxEpoch||
           !producer_.closedAndIdle()||!consumer_.closedAndIdle()||
           (mode!=Mode::Mfsk16&&mode!=Mode::Mfsk32)||
           sampleToleranceUs>PcmAssembler::kMaxToleranceUs||blockToleranceUs>3000)
            return 0;
        if(!session_.configure(mode,centerHz,4000,allowKnownGaps))return 0;
        queue_.resetQuiescent();
        assembler_.configureQuiescent(sampleToleranceUs,allowKnownGaps);
        continuity_=PcmContinuity(blockToleranceUs,sampleToleranceUs);
        hasBlock_=false;lastBlockStartUs_=0;
        ++epoch_; // never recycle tokens during this object's lifetime
        // Both gates proven closed and idle, only this controller opens.
        if(!producer_.open(epoch_)||!consumer_.open(epoch_)) {
            producer_.close();consumer_.close();session_.stop();return 0;
        }
        active_=true;
        return epoch_;
    }
    InputResult submit(Epoch epoch,int16_t sample,uint64_t sequence,
                       int64_t stampUs,bool sourceGap=false,unsigned knownMissingBefore=0) {
        if(!producer_.tryEnter(epoch))return InputResult::Inactive;
        const auto result=assembler_.push(queue_,sample,sequence,stampUs,sourceGap,knownMissingBefore);
        producer_.leave();
        return result;
    }
    // One consumer worker; each call consumes at most one block. A
    // competing snapshot attempt cannot read the session concurrently.
    bool processOne(Epoch epoch) {
        if(!consumer_.tryEnter(epoch))return false;
        PcmBlock block;
        const bool ok=queue_.tryPop(block);
        if(ok) {
            feedPcmBlock(block,continuity_,session_);
            hasBlock_=true;lastBlockStartUs_=block.startUs;
        }
        consumer_.leave();
        return ok;
    }
    bool snapshot(Epoch epoch,RxSnapshot& out) {
        if(!consumer_.tryEnter(epoch))return false;
        out.epoch=epoch;out.state=session_.state();out.losses=session_.losses();
        out.acquisitions=session_.acquisitions();out.revision=session_.output().revision();
        out.observedSymbols=session_.observedSymbols();
        out.centerHz=session_.centerHz();out.hasBlock=hasBlock_;
        out.lastBlockStartUs=lastBlockStartUs_;
        const auto n=session_.output().size();
        std::memset(out.text,0,sizeof(out.text));
        std::memcpy(out.text,session_.output().text(),n);
        consumer_.leave();
        return true;
    }
    // Stop rejects new entrants. Existing admitted calls may finish,
    // therefore the controller must wait for finishStop before restarting.
    bool requestStop(Epoch epoch) {
        if(!active_||epoch!=epoch_)return false;
        producer_.close();consumer_.close();return true;
    }
    bool finishStop(Epoch epoch) {
        if(!active_||epoch!=epoch_||!producer_.closedAndIdle()||
           !consumer_.closedAndIdle())return false;
        session_.stop();queue_.resetQuiescent();hasBlock_=false;active_=false;
        return true;
    }
private:
    EpochGate producer_,consumer_;
    PcmQueue queue_;
    PcmAssembler assembler_;
    TextSession session_;
    PcmContinuity continuity_{0};
    Epoch epoch_=0; // control-owned, never read by data-plane callers
    bool active_=false,hasBlock_=false;
    int64_t lastBlockStartUs_=0;
};
}
