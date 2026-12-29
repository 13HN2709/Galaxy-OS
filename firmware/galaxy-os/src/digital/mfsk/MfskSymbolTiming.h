#pragma once
#include "MfskToneBank.h"
#include "MfskFrequencyTracker.h"

namespace mfsk {
// Coarse acquisition at a configured center and nominal sample rate.
// A phase estimate is NOT protocol identification or FEC validity.
enum class TimingEvent : uint8_t { None, Acquired, Symbol, Erasure, Lost };
class SymbolTiming {
public:
    bool configure(Mode mode, float centerHz, uint32_t rate, bool trackFrequency=false) {
        mode_=mode;rate_=rate;anchor_=centerHz;
        tracking_=trackFrequency;
        n_=bank_.configure(mode,centerHz,rate)?bank_.symbolSamples():0;
        if(tracking_&&!tracker_.configure(mode,centerHz,rate)) n_=0;
        hop_=n_/kPhases;
        reset();
        needsCenter_=false;
        return n_!=0;
    }
    void reset() {
        // A tracked stream cannot safely reuse its old center after a
        // transport gap/loss. Require a fresh configure from the caller.
        needsCenter_=tracking_;
        if(tracking_&&n_) {
            tracker_.reset();
            bank_.configure(mode_,anchor_,rate_);
        }
        write_=filled_=until_=0;
        phase_=epochs_=0;
        selected_=kPhases;
        bad_=same_=0;
        last_=kTones;
        for(auto& c:candidates_) c=Candidate{};
    }
    bool acquired() const { return selected_<kPhases; }
    float centerHz() const { return n_?(tracking_?tracker_.centerHz():anchor_):0.0f; }
    // A caller must reset the downstream FEC/parser on Acquired, Lost or
    // discontinuity. Feed every sample in order, or call reset on a gap.
    // With tracking enabled, loss/reset additionally requires a fresh center
    // search and configure before samples are accepted again.
    // Output metrics are assigned only for Symbol/Erasure.
    TimingEvent push(int16_t sample, SymbolMetrics& output) {
        if(!n_||needsCenter_) return TimingEvent::None;
        ring_[write_]=ring_[write_+n_]=sample;
        if(++write_==n_) write_=0;
        if(filled_<n_) {
            if(++filled_<n_) return TimingEvent::None;
            until_=1;
        }
        if(--until_) return TimingEvent::None;
        until_=hop_;
        const auto phase=phase_;
        phase_=uint8_t((phase_+1)%kPhases);
        if(acquired()) {
            if(phase!=selected_) return TimingEvent::None;
            auto m=bank_.analyse(ring_+write_,n_);
            if(!usable(m)||(tracking_&&!tracker_.update(ring_+write_,n_,m))) {
                if(++bad_>=6) { reset(); return TimingEvent::Lost; }
                output=SymbolMetrics{};
                return TimingEvent::Erasure;
            }
            if(tracking_&&!bank_.configure(mode_,tracker_.centerHz(),rate_)) {
                reset();return TimingEvent::Lost;
            }
            bad_=0;
            if(m.bestTone==last_) {
                if(++same_>=48) { reset(); return TimingEvent::Lost; }
            } else { last_=m.bestTone; same_=0; }
            output=m;
            return TimingEvent::Symbol;
        }

        const auto m=bank_.analyse(ring_+write_,n_);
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
            return TimingEvent::Acquired;
        }
        epochs_=0;
        for(auto& trial:candidates_) trial=Candidate{};
        return TimingEvent::None;
    }
private:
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
    Mode mode_=Mode::Mfsk16;
    uint32_t rate_=0;
    float anchor_=0;
    bool tracking_=false,needsCenter_=false;
    // Duplicated circular storage gives a contiguous last N samples without
    // copying windows; bounded to the longest supported 6-kHz symbol.
    int16_t ring_[2*384]{};
    Candidate candidates_[kPhases]{};
    std::size_t n_=0,hop_=0,write_=0,filled_=0,until_=0;
    uint8_t phase_=0,epochs_=0,selected_=kPhases,bad_=0,same_=0,last_=kTones;
};
} // namespace mfsk
