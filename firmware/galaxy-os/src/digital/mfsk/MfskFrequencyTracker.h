#pragma once
#include "MfskToneBank.h"

namespace mfsk {
// Decision-directed small-error audio frequency tracking, AFTER timing and
// center acquisition. Never changes the RF frequency or claims modem identity.
// A full-tone jump is intrinsically ambiguous; require separate reacquisition
// and message-quality gates. This is not a sample-clock tracking loop.
class FrequencyTracker {
public:
    bool configure(Mode mode,float centerHz,uint32_t rate) {
        n_=0;anchor_=center_=0.0f;
        const auto n=samplesPerSymbol(mode,rate);
        const float spacing=toneSpacing(mode);
        // Keep both probes and all allowed tracking centers within the
        // existing tone bank's conservative input-frequency limits.
        if(!n||!std::isfinite(centerHz)||!spacing||
           toneFrequency(mode,centerHz,0)-(kTravel+kProbe)*spacing<100.0f||
           toneFrequency(mode,centerHz,kTones-1)+(kTravel+kProbe)*spacing>float(rate)/2.0f-100.0f)
            return false;
        mode_=mode;rate_=rate;spacing_=spacing;anchor_=center_=centerHz;n_=n;
        for(std::size_t i=0;i<n;++i)
            window_[i]=0.5f-0.5f*std::cos(2.0f*kPi*float(i)/float(n));
        return true;
    }
    void reset() {center_=anchor_;}
    float centerHz() const {return center_;}
    // Consume a complete symbol with the current center's own tone metrics.
    // False means no reliable correction: caller must not trust a stale
    // decision and should count an erasure, eventually reacquire.
    bool update(const int16_t* samples,std::size_t n,const SymbolMetrics& metrics) {
        if(!n_||!samples||n!=n_||!metrics.valid||
           metrics.bestTone>=kTones||!(metrics.peakFraction>=0.18f)||
           !(metrics.dominance>=2.0f)) return false;
        constexpr unsigned kCount=3;
        float coeff[kCount]{},a[kCount]{},b[kCount]{};
        const float f=toneFrequency(mode_,center_,metrics.bestTone);
        for(unsigned j=0;j<kCount;++j)
            coeff[j]=2.0f*std::cos(2.0f*kPi*(f+(float(j)-1.0f)*kProbe*spacing_)/float(rate_));
        int32_t sum=0;
        for(std::size_t i=0;i<n;++i) sum+=samples[i];
        const float mean=float(sum)/float(n);
        float energy=0;
        for(std::size_t i=0;i<n;++i) {
            const float x=(float(samples[i])-mean)*window_[i];
            energy+=x*x;
            for(unsigned j=0;j<kCount;++j) {
                const float y=x+coeff[j]*a[j]-b[j];b[j]=a[j];a[j]=y;
            }
        }
        if(!(energy>float(n))) return false;
        float power[kCount]{};
        for(unsigned j=0;j<kCount;++j)
            power[j]=a[j]*a[j]+b[j]*b[j]-coeff[j]*a[j]*b[j];
        const float peak=power[1];
        const float curvature=2.0f*peak-power[0]-power[2];
        if(!(peak>=0.26f*float(n)*energy)||!(curvature>0.0f)) return false;
        const float residual=0.5f*kProbe*(power[2]-power[0])/curvature;
        if(!std::isfinite(residual)||std::fabs(residual)>0.32f) return false;
        // Low loop gain and hard per-symbol slew limit prevent following
        // a noisy individual estimate. Total travel is bounded relative
        // to the last independent center acquisition.
        float correction=0.15f*residual;
        if(correction>kMaxStep) correction=kMaxStep;
        if(correction< -kMaxStep) correction=-kMaxStep;
        const float next=center_+correction*spacing_;
        if(std::fabs(next-anchor_)>kTravel*spacing_) return false;
        center_=next;
        return true;
    }
private:
    static constexpr float kProbe=0.35f,kTravel=2.0f,kMaxStep=0.025f;
    Mode mode_=Mode::Mfsk16;
    uint32_t rate_=0;
    std::size_t n_=0;
    float spacing_=0,anchor_=0,center_=0,window_[384]{};
};
} // namespace mfsk
