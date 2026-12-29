#pragma once
#include "MfskToneBank.h"
#include "MfskFrequencyTracker.h"
#include "MfskClockTracker.h"
#include "MfskObservedToneFit.h"

namespace mfsk {
// Coarse acquisition at a configured center and nominal sample rate.
// A phase estimate is NOT protocol identification or FEC validity.
enum class TimingEvent : uint8_t { None, Acquired, Symbol, Erasure, Lost };
class SymbolTiming {
public:
    bool configure(Mode mode, float centerHz, uint32_t rate, bool trackFrequency=false, bool trackClock=false,bool allowObservedFit=false) {
        mode_=mode;rate_=rate;anchor_=centerHz;
        tracking_=trackFrequency;clocking_=trackClock;observedFit_=allowObservedFit;
        n_=bank_.configure(mode,centerHz,rate)?bank_.symbolSamples():0;
        if(tracking_&&!tracker_.configure(mode,centerHz,rate)) n_=0;
        hop_=n_/kPhases;capacity_=clocking_?2*n_:n_;
        reset();
        needsCenter_=false;
        return n_!=0;
    }
    void reset() {
        // An optionally tracked stream cannot safely reuse its old center after a
        // transport gap/loss. Require a fresh configure from the caller.
        needsCenter_=tracking_||clocking_;lastObservedFit_=false;
        clock_.reset();
        if(tracking_&&n_) {
            tracker_.reset();
            bank_.configure(mode_,anchor_,rate_);
        }
        write_=filled_=until_=clean_=0;
        phase_=epochs_=0;
        selected_=kPhases;
        bad_=same_=0;
        last_=kTones;
        for(auto& c:candidates_) c=Candidate{};
    }
    bool lastObservedFit() const { return lastObservedFit_; }
    bool acquired() const { return selected_<kPhases; }
    int clockAdjustment() const { return clock_.adjustment(); }
    unsigned clockObservations() const { return clock_.observations(); }
    float centerHz() const { return n_?(tracking_?tracker_.centerHz():anchor_):0.0f; }
    // A caller must reset the downstream FEC/parser on Acquired, Lost or
    // discontinuity. Feed every grid position in order via push/pushMissing,
    // or call reset on an unknown discontinuity.
    // With either tracking option enabled, loss/reset requires a fresh center
    // search and configure before samples are accepted again.
    // Output metrics are assigned only for Symbol/Erasure.
    TimingEvent push(int16_t sample, SymbolMetrics& output) { return advance(sample,true,output); }
    // Preserve the nominal symbol grid without treating an absent sample
    // as silence or a measured ADC value.
    TimingEvent pushMissing(SymbolMetrics& output) { return advance(0,false,output); }
private:
    TimingEvent advance(int16_t sample,bool valid,SymbolMetrics& output) {
        lastObservedFit_=false;
        if(!n_||needsCenter_) return TimingEvent::None;
        if(!valid)clean_=0;
        else if(clean_<capacity_)++clean_;
        ring_[write_]=ring_[write_+capacity_]=sample;
        if(observedFit_) {
            observed_.set(write_,valid);observed_.set(write_+capacity_,valid);
        }
        if(++write_==capacity_) write_=0;
        if(filled_<capacity_) ++filled_;
        if(filled_<n_) return TimingEvent::None;
        if(filled_==n_&&!until_) until_=1;
        if(--until_) return TimingEvent::None;
        if(clocking_&&acquired()) {
            until_=n_;
            return deliver(output,ring_+write_+capacity_-n_);
        }
        until_=hop_;
        const auto phase=phase_;
        phase_=uint8_t((phase_+1)%kPhases);
        if(acquired()) {
            if(phase!=selected_) return TimingEvent::None;
            return deliver(output,ring_+write_+capacity_-n_);
        }

        const auto m=clean_>=n_?bank_.analyse(ring_+write_+capacity_-n_,n_):SymbolMetrics{};
        auto& c=candidates_[phase];
        if(m.valid) c.score+=m.peakFraction>0.5f?0.5f:m.peakFraction;
        if(usable(m)) {
            ++c.good;
            c.tones|=uint16_t(1u<<m.bestTone);
            if(c.last<kTones&&c.last!=m.bestTone) ++c.transitions;
            c.last=m.bestTone;
        } else c.last=kTones;
        if(phase!=kPhases-1||++epochs_<kEpochs) return TimingEvent::None;
        uint8_t best=0;
        float weakest=candidates_[0].score;
        for(uint8_t i=1;i<kPhases;++i) {
            if(candidates_[i].score>candidates_[best].score) best=i;
            if(candidates_[i].score<weakest) weakest=candidates_[i].score;
        }
        const auto winner=candidates_[best];
        // At least four different confident tones and many transitions;
        // phase-dependent energy concentration separates real symbol
        // boundaries from an unmodulated carrier. Thresholds are conservative
        // host-test starting values, not calibrated sensitivity guarantees.
        if(winner.good>=18&&winner.transitions>=6&&countTones(winner.tones)>=4&&
           winner.score>=0.30f*kEpochs&&winner.score-weakest>=0.055f*kEpochs) {
            selected_=best;
            if(clocking_) { const unsigned delta=(unsigned(best)+kPhases-phase)%kPhases; until_=(delta?delta:kPhases)*hop_; }
            return TimingEvent::Acquired;
        }
        epochs_=0;
        for(auto& trial:candidates_) trial=Candidate{};
        return TimingEvent::None;
    }
    TimingEvent deliver(SymbolMetrics& output,const int16_t* samples) {
        const bool incomplete=clean_<n_;
        auto m=!incomplete?bank_.analyse(samples,n_):SymbolMetrics{};
        const float detectedCenter=centerHz();
        if(incomplete&&observedFit_) {
            m=fitObservedTone(mode_,detectedCenter,rate_,samples,n_,observed_,
                              std::size_t(samples-ring_));
            if(usable(m)) {
                // A qualified partial result may inform FEC, but supplies no
                // adjacent-transition or frequency tracking evidence.
                bad_=0;clock_.reset();
                if(m.bestTone==last_) {
                    if(++same_>=48) { reset();return TimingEvent::Lost; }
                } else { last_=m.bestTone;same_=0; }
                lastObservedFit_=true;output=m;return TimingEvent::Symbol;
            }
        }
        if(incomplete||!usable(m)||(tracking_&&!tracker_.update(samples,n_,m))) {
            if(clocking_) { clock_.reset();last_=kTones; }
            if(++bad_>=6) { reset(); return TimingEvent::Lost; }
            output=SymbolMetrics{};
            return TimingEvent::Erasure;
        }
        if(tracking_&&!bank_.configure(mode_,tracker_.centerHz(),rate_)) {
            reset();return TimingEvent::Lost;
        }
        bad_=0;
        if(clocking_&&clean_>=2*n_) {
            const int correction=clock_.update(ring_+write_,n_,mode_,detectedCenter,rate_,last_,m.bestTone);
            until_=std::size_t(int(n_)+correction);
        }
        if(m.bestTone==last_) {
            if(++same_>=48) { reset(); return TimingEvent::Lost; }
        } else { last_=m.bestTone; same_=0; }
        output=m;
        return TimingEvent::Symbol;
    }
    static constexpr uint8_t kPhases=8,kEpochs=24;
    struct Candidate {
        float score=0.0f;
        uint16_t tones=0;
        uint8_t good=0,transitions=0,last=kTones;
    };
    static bool usable(const SymbolMetrics& m) {
        return m.valid&&m.peakFraction>=0.18f&&m.dominance>=2.0f;
    }
    static uint8_t countTones(uint16_t m) {
        uint8_t n=0;
        while(m) { n+=m&1u; m>>=1; }
        return n;
    }
    ToneBank bank_;
    FrequencyTracker tracker_;
    ClockTracker clock_;
    Mode mode_=Mode::Mfsk16;
    uint32_t rate_=0;
    float anchor_=0;
    bool tracking_=false,clocking_=false,needsCenter_=false,observedFit_=false,lastObservedFit_=false;
    // Duplicated circular storage gives a contiguous latest N samples
    // (2N when clock recovery is selected). Capacity stays bounded
    // to the longest supported 6-kHz symbol; no heap or window copying.
    int16_t ring_[4*384]{};
    ObservedMask observed_;
    Candidate candidates_[kPhases]{};
    std::size_t n_=0,hop_=0,capacity_=0,write_=0,filled_=0,until_=0,clean_=0;
    uint8_t phase_=0,epochs_=0,selected_=kPhases,bad_=0,same_=0,last_=kTones;
};
} // namespace mfsk
