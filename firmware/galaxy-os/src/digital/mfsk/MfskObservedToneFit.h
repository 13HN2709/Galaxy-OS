#pragma once
#include "MfskToneBank.h"

namespace mfsk {
// Explicit validity on the nominal sample grid. A missing position has no
// measured value; the corresponding PCM storage is never read by the fit.
// Enough bits for the duplicated 2N ring at the largest 6-kHz geometry.
class ObservedMask {
public:
    static constexpr std::size_t kPositions=4*384;
    void set(std::size_t i,bool observed) {
        const auto bit=uint8_t(1u<<(i%8));
        if(observed)bits_[i/8]|=bit;
        else bits_[i/8]&=uint8_t(~bit);
    }
    bool get(std::size_t i) const { return (bits_[i/8]>>(i%8))&1u; }
private:
    uint8_t bits_[kPositions/8]{};
};

// Fit each candidate tone with sine, cosine and DC using *only* observed
// positions, without shortening the time grid. Experimental receiver-side
// evidence for a partially observed, already aligned symbol. Never used
// to acquire a mode, retune a radio, or estimate a timing/frequency correction.
inline SymbolMetrics fitObservedTone(Mode mode,float center,uint32_t rate,
        const int16_t* samples,std::size_t n,const ObservedMask& mask,std::size_t first) {
    SymbolMetrics out{};
    if(!samples||!n||n!=samplesPerSymbol(mode,rate)||
       first>ObservedMask::kPositions||n>ObservedMask::kPositions-first||
       !std::isfinite(center)||toneFrequency(mode,center,0)<100.0f||
       toneFrequency(mode,center,kTones-1)>float(rate)/2.0f-100.0f)return out;
    unsigned count=0;
    float sum=0,squared=0;
    for(std::size_t i=0;i<n;++i)if(mask.get(first+i)) {
        const float v=float(samples[i])/32768.0f;
        sum+=v;squared+=v*v;++count;
    }
    // A conservative, bounded missing-data budget per symbol, not per
    // gap report. Larger or repeated holes remain neutral erasures.
    const std::size_t missing=n-count;
    if(!missing||missing>8||missing*16>n)return out;
    const float inv=1.0f/float(count);
    const float energy=squared-sum*sum*inv;
    if(!(energy>float(count)/(32768.0f*32768.0f)))return out;
    float best=0,second=0;
    for(std::size_t tone=0;tone<kTones;++tone) {
        const float angle=2.0f*kPi*toneFrequency(mode,center,tone)/float(rate);
        const float ca=std::cos(angle),sa=std::sin(angle);
        float c=1,s=0,cc=0,ss=0,cs=0,sc=0,sd=0,xc=0,xs=0;
        for(std::size_t i=0;i<n;++i) {
            if(mask.get(first+i)) {
                const float v=float(samples[i])/32768.0f;
                sc+=c;sd+=s;cc+=c*c;ss+=s*s;cs+=c*s;xc+=v*c;xs+=v*s;
            }
            // Advance oscillator at every position, including missing ones.
            const float next=c*ca-s*sa;s=s*ca+c*sa;c=next;
        }
        // Eliminate constant offset, then solve the 2x2 normal equations.
        cc-=sc*sc*inv;ss-=sd*sd*inv;cs-=sc*sd*inv;
        xc-=sum*sc*inv;xs-=sum*sd*inv;
        const float det=cc*ss-cs*cs;
        if(!std::isfinite(det)||det<0.10f*float(count)*float(count))return SymbolMetrics{};
        float explained=(ss*xc*xc+cc*xs*xs-2.0f*cs*xc*xs)/det;
        if(!std::isfinite(explained)||explained<0||explained>energy*1.001f)return SymbolMetrics{};
        if(explained>energy)explained=energy; // float roundoff only
        const float power=explained/energy;
        out.power[tone]=power;
        if(power>best){second=best;best=power;out.bestTone=uint8_t(tone);}
        else if(power>second)second=power;
    }
    // A strong fit and clear runner-up separation are required; do not
    // reinterpret ambiguous partial data as confident soft bits.
    if(best<0.80f||best<3.0f*second)return SymbolMetrics{};
    out.grayWord=grayDecode(out.bestTone);
    out.peakFraction=best*0.5f;
    out.dominance=best/(second+1.0e-8f);
    const float confidence=0.75f*float(count)/float(n);
    for(std::size_t bit=0;bit<kBits;++bit) {
        float one=0,zero=0;
        const uint8_t b=uint8_t(1u<<(kBits-1u-bit));
        for(std::size_t tone=0;tone<kTones;++tone) {
            float& peak=(grayDecode(uint8_t(tone))&b)?one:zero;
            if(out.power[tone]>peak)peak=out.power[tone];
        }
        out.soft[bit]=confidence*(one-zero)/(one+zero+1.0e-8f);
    }
    out.valid=out.dominant=true;
    return out;
}
} // namespace mfsk
