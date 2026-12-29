#pragma once
#include "MfskToneBank.h"

namespace mfsk {
// Coarse acquisition for a caller-selected MFSK mode. Searches the AUDIO
// center, not RF frequency. No automatic mode detection or text validity.
// A successful estimate requires evidence for both ends of a 16-tone lattice.
// Reset on unknown discontinuities; explicitly counted missing positions
// carry no evidence. Verify with SymbolTiming and a separate FEC gate.
class CenterSearch {
public:
    static constexpr int kBinsPerTone=8, kRadius=3*kBinsPerTone;
    static constexpr int kCandidates=2*kRadius+1;
    static constexpr int kGrid=(int(kTones)-1)*kBinsPerTone+2*kRadius+3;
    static constexpr unsigned kWindows=192;
    bool configure(Mode mode,float nominalHz,uint32_t rate) {
        n_=0;
        reset();
        const auto n=samplesPerSymbol(mode,rate);
        const float spacing=toneSpacing(mode);
        if(!n||!std::isfinite(nominalHz)||!spacing) return false;
        const float first=nominalHz-(7.5f+3.0f+1.0f/kBinsPerTone)*spacing;
        const float last=first+float(kGrid-1)*spacing/kBinsPerTone;
        if(first<100.0f||last>float(rate)/2.0f-100.0f) return false;
        nominal_=nominalHz;
        spacing_=spacing;
        for(int i=0;i<kGrid;++i)
            coeff_[i]=2.0f*std::cos(2.0f*kPi*(first+i*spacing/kBinsPerTone)/float(rate));
        for(std::size_t i=0;i<n;++i) window_[i]=0.5f-0.5f*std::cos(2.0f*kPi*float(i)/float(n));
        n_=n;
        hop_=n/4;
        binsPerSample_=kGrid/int(hop_);
        binsRemainder_=kGrid%int(hop_);
        return true;
    }
    void reset() {
        filled_=windows_=good_=clean_=0;
        pending_=false;
        bin_=best_=credit_=lastBins_=0;
        energy_=0.0f;
        for(auto& c:candidates_) c=Candidate{};
    }
    // Returns true only for a new estimate. The output otherwise stays
    // unchanged. Uses the same 192 quarter-step overlapping windows;
    // each frozen window is analysed across the following hop.
    // The result is delayed exactly one hop compared to batch processing.
    // Exposes Goertzel work for regression checks; not a CPU time metric.
    unsigned lastGridBins() const { return unsigned(lastBins_); }
    bool push(int16_t sample,float& centerHz) { return advance(sample,true,centerHz); }
    // A known missing grid position advances time but supplies no evidence.
    bool pushMissing(float& centerHz) { return advance(0,false,centerHz); }
private:
    bool advance(int16_t sample,bool valid,float& centerHz) {
        lastBins_=0;
        if(!n_) return false;
        if(!valid)clean_=0;
        else if(clean_<n_)++clean_;
        samples_[filled_++]=sample; // unobserved placeholder is never analysed
        if(pending_&&energy_>float(n_)) {
            // Distribute exactly kGrid complete bin recurrences over hop_
            // samples. Bresenham-like remainder avoids per-sample division.
            int budget=binsPerSample_;
            credit_+=binsRemainder_;
            if(credit_>=int(hop_)) {credit_-=int(hop_);++budget;}
            for(int i=0;i<budget;++i) {
                if(bin_>=kGrid)break;
                analyseBin(bin_++);
                ++lastBins_;
            }
        }
        if(filled_!=n_) return false;
        bool found=false;
        if(pending_) {
            if(bin_==kGrid)vote();
            // Count even quiet windows, exactly as the original batch.
            if(++windows_==kWindows) {
                found=select(centerHz);
                windows_=good_=0;
                for(auto& c:candidates_) c=Candidate{};
            }
        }
        // The previous frozen window has completed. Only now overwrite
        // weighted_: newly arriving samples never change its evidence.
        if(clean_>=n_)prepare();
        else {
            // Incomplete window counts toward the acquisition time budget,
            // but cannot vote or execute any Goertzel recurrences.
            energy_=0.0f;bin_=best_=credit_=0;pending_=true;
        }
        for(std::size_t i=0;i<3*n_/4;++i) samples_[i]=samples_[i+hop_];
        filled_=3*n_/4;
        return found;
    }
    struct Candidate {
        float residual=0.0f, squared=0.0f;
        uint16_t tones=0;
        uint8_t count=0, low=0, high=0;
    };
    void prepare() {
        int32_t sum=0;
        for(std::size_t i=0;i<n_;++i) sum+=samples_[i];
        const float mean=float(sum)/float(n_);
        energy_=0.0f;
        for(std::size_t i=0;i<n_;++i) {
            const float x=(float(samples_[i])-mean)*window_[i];
            weighted_[i]=x;
            energy_+=x*x;
        }
        bin_=best_=credit_=0;
        pending_=true;
    }
    void analyseBin(int k) {
        float a=0,b=0;
        const float c=coeff_[k];
        for(std::size_t i=0;i<n_;++i) {
            const float q=weighted_[i]+c*a-b;
            b=a;a=q;
        }
        const float p=a*a+b*b-c*a*b;
        power_[k]=p>0.0f?p:0.0f;
        if(power_[k]>power_[best_])best_=k;
    }
    void vote() {
        const int best=best_;
        const float energy=energy_;
        // Edge peaks cannot be interpolated. A large concentration in
        // a single tone is needed before a window can vote.
        if(best==0||best==kGrid-1||power_[best]<0.29f*float(n_)*energy) return;
        const float l=power_[best-1],m=power_[best],r=power_[best+1];
        const float curvature=2.0f*m-l-r;
        if(!(curvature>0.0f)) return;
        float delta=0.5f*(r-l)/curvature;
        if(!std::isfinite(delta)||std::fabs(delta)>0.51f) return;
        // A second comparable peak a full tone away is not clean evidence.
        float rival=0;
        for(int k=0;k<kGrid;++k)
            if(std::abs(k-best)>=kBinsPerTone+2&&power_[k]>rival) rival=power_[k];
        if(m<2.0f*rival) return;
        ++good_;
        const float peak=float(best)+delta;
        for(int k=0;k<kCandidates;++k) {
            const float rel=(peak-float(k+1))/kBinsPerTone;
            const int tone=int(std::floor(rel+0.5f));
            const float error=rel-float(tone);
            if(tone<0||tone>=int(kTones)||std::fabs(error)>0.18f) continue;
            auto& c=candidates_[k];
            ++c.count;
            c.residual+=error;
            c.squared+=error*error;
            c.tones|=uint16_t(1u<<tone);
            if(tone==0) ++c.low;
            if(tone==int(kTones)-1) ++c.high;
        }
    }
    bool viable(const Candidate& c) const {
        unsigned distinct=0;
        for(uint16_t m=c.tones;m;m>>=1) distinct+=m&1u;
        return c.count>=36&&unsigned(c.count)*10>=good_*8&&
               c.low>=2&&c.high>=2&&distinct>=12;
    }
    bool select(float& out) const {
        int best=-1;
        float score=0.0f;
        for(int k=0;k<kCandidates;++k) {
            const auto& c=candidates_[k];
            if(!viable(c)) continue;
            // Penalize missing clean peaks as well as lattice residual.
            const float s=(c.squared+0.06f*(good_-c.count))/float(good_);
            if(best<0||s<score) { best=k;score=s; }
        }
        if(best<0) return false;
        // Do not choose between widely separated plausible lattices.
        for(int k=0;k<kCandidates;++k)
            if(std::abs(k-best)>=kBinsPerTone/2&&viable(candidates_[k])) return false;
        const auto& c=candidates_[best];
        const float offset=float(best-kRadius)/kBinsPerTone+c.residual/float(c.count);
        if(std::fabs(offset)>3.0f) return false;
        out=nominal_+spacing_*offset;
        return true;
    }
    float nominal_=0.0f,spacing_=0.0f;
    std::size_t n_=0,filled_=0,hop_=0,clean_=0;
    float energy_=0.0f;
    int bin_=0,best_=0,credit_=0,lastBins_=0;
    int binsPerSample_=0,binsRemainder_=0;
    bool pending_=false;
    unsigned windows_=0,good_=0;
    float coeff_[kGrid]{},power_[kGrid]{},window_[384]{},weighted_[384]{};
    int16_t samples_[384]{};
    Candidate candidates_[kCandidates]{};
};
} // namespace mfsk
