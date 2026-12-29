#pragma once
// Isolated 4 kHz source scheduler. No task, GPIO, global clock, sleep,
// watchdog, capture subscription or radio ownership is implemented here.
#include "MfskRxRuntime.h"
#include <cstdint>
#include <limits>

namespace mfsk {
enum class AdcReadStatus : uint8_t { Observed, Timeout, Fault };
struct AdcObservation {
    AdcReadStatus status=AdcReadStatus::Fault;
    int16_t pcm=0;
    int64_t startedUs=0,finishedUs=0; // actual clock readings bracketing the ADC call
};
enum class CaptureStep : uint8_t { Inactive, Waiting, Skipped, Missing, Observed, Rejected, Fault };
struct CaptureLimits {
    // Experimental; actual device timing must be measured before activation.
    uint32_t startLateUs=25;
    uint32_t conversionUs=75;
};
struct CaptureCounters {
    uint32_t attempts=0,observed=0,missed=0,timeouts=0,ambiguous=0,dropped=0;
    uint32_t maxStartLateUs=0,maxReadUs=0;
};

// One producer owns this object. Read observations and counters only from
// that producer, or after it has joined. No allocations and no catch-up read
// bursts. Sequence indexes contractual scheduled positions, never ADC values.
class CaptureGrid {
public:
    static constexpr int64_t kPeriodUs=250;
    static constexpr unsigned kMaximumKnownMissing=8;
    static bool validLimits(CaptureLimits limits) {
        return limits.startLateUs<=125&&limits.conversionUs>0&&
               limits.conversionUs<=125-limits.startLateUs;
    }
    bool start(int64_t firstDeadlineUs,CaptureLimits limits={},uint64_t firstSequence=0) {
        if(active_||!validLimits(limits)||firstDeadlineUs<0||
           firstDeadlineUs>INT64_MAX-kPeriodUs)return false;
        limits_=limits;next_=firstDeadlineUs;lastClock_=0;sequence_=firstSequence;
        pending_=0;hard_=false;hasObserved_=false;counters_={};active_=true;
        return true;
    }
    void stop() { active_=false; }
    bool active() const { return active_; }
    int64_t nextDeadlineUs() const { return next_; }
    CaptureCounters countersQuiescent() const { return counters_; }

    // reader() makes at most one ADC attempt and reports the monotonic
    // start/completion readings. submit() is RxRuntime::submit bound to
    // an immutable epoch. The completion timestamp is an actual reading,
    // NOT a claim of the precise conversion aperture within that interval.
    template<class Reader,class Submit>
    CaptureStep poll(int64_t now,Reader&& reader,Submit&& submit) {
        if(!active_)return CaptureStep::Inactive;
        if(now<lastClock_)return fault(); // ambiguous/reversed source clock
        lastClock_=now;
        if(now<next_)return CaptureStep::Waiting;
        const uint64_t late=uint64_t(now)-uint64_t(next_);
        if(late>limits_.startLateUs) {
            // We explicitly did not attempt expired scheduled positions.
            // Jump in O(1), retaining the original grid, no fake ADC data.
            const uint64_t expired=(late-limits_.startLateUs+uint64_t(kPeriodUs)-1)/uint64_t(kPeriodUs);
            if(!advance(expired))return fault();
            noteMissing(expired);
            if(now<next_)return CaptureStep::Skipped;
        }
        const int64_t due=next_;
        const uint64_t index=sequence_;
        if(!advance(1))return fault();
        increment(counters_.attempts);
        const AdcObservation o=reader();
        if(o.startedUs<now||o.finishedUs<o.startedUs)return fault();
        lastClock_=o.finishedUs;
        const uint64_t startLate=uint64_t(o.startedUs)-uint64_t(due);
        const uint64_t duration=uint64_t(o.finishedUs)-uint64_t(o.startedUs);
        maximum(counters_.maxStartLateUs,startLate);maximum(counters_.maxReadUs,duration);
        if(o.status==AdcReadStatus::Fault)return fault();
        if(startLate>limits_.startLateUs||duration>limits_.conversionUs) {
            // The conversion aperture is not confined to the qualified slot.
            // Discard even an apparently valid ADC result; require hard rebase.
            increment(counters_.ambiguous);hard_=true;noteMissing(1);
            return CaptureStep::Rejected;
        }
        if(o.status==AdcReadStatus::Timeout){
            increment(counters_.timeouts);noteMissing(1);return CaptureStep::Missing;
        }
        if(o.status!=AdcReadStatus::Observed)return fault();
        const unsigned known=hasObserved_&&!hard_?pending_:0;
        const auto result=submit(o.pcm,index,o.finishedUs,hard_,known);
        increment(counters_.observed);
        pending_=0;hard_=false;hasObserved_=true;
        if(result==InputResult::Inactive){stop();return CaptureStep::Inactive;}
        if(result==InputResult::Invalid){hard_=true;return CaptureStep::Rejected;}
        if(result==InputResult::Dropped){increment(counters_.dropped);return CaptureStep::Rejected;}
        return CaptureStep::Observed;
    }
private:
    static void increment(uint32_t& v,uint64_t n=1) {
        v=n>UINT32_MAX-v?UINT32_MAX:v+static_cast<uint32_t>(n);
    }
    static void maximum(uint32_t& v,uint64_t n) {
        if(n>v)v=n>UINT32_MAX?UINT32_MAX:static_cast<uint32_t>(n);
    }
    bool advance(uint64_t count) {
        if(count>uint64_t(INT64_MAX-next_)/uint64_t(kPeriodUs))return false;
        next_+=static_cast<int64_t>(count*uint64_t(kPeriodUs));
        sequence_+=count;return true;
    }
    void noteMissing(uint64_t count) {
        increment(counters_.missed,count);
        if(count>kMaximumKnownMissing-pending_) {hard_=true;pending_=0;}
        else pending_+=static_cast<unsigned>(count);
    }
    CaptureStep fault() {
        increment(counters_.ambiguous);stop();return CaptureStep::Fault;
    }
    CaptureLimits limits_{};
    CaptureCounters counters_{};
    int64_t next_=0,lastClock_=0;
    uint64_t sequence_=0;
    unsigned pending_=0;
    bool active_=false,hard_=false,hasObserved_=false;
};
}
