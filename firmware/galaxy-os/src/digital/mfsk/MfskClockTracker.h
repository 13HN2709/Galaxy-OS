#pragma once
#include "MfskToneBank.h"

namespace mfsk {
// Optional phase correction after symbol acquisition. This measures a
// transition between two already detected tones, not mode/FEC validity.
// Fits independent sine/cosine amplitudes and DC on either side of the
// predicted transition, so amplitude and carrier phase steps do not bias
// the estimate as much as comparing two raw Goertzel magnitudes.
class ClockTracker {
public:
    void reset() { carry_=0; adjustment_=0; observed_=0; }
    int adjustment() const { return adjustment_; }
    unsigned observations() const { return observed_; }
    // 'two' contains the latest two nominal symbols. The transition under
    // test is at n; search only +/- n/8 inside a fixed n-sample window.
    // The following symbol is scheduled by the caller, never retiming ADC.
    int update(const int16_t* two, std::size_t n, Mode mode, float center,
               uint32_t rate, uint8_t previous, uint8_t current) {
        adjustment_=0;
        if(!two||n!=samplesPerSymbol(mode,rate)||!n||
           previous>=kTones||current>=kTones||previous==current||
           !std::isfinite(center)||
           toneFrequency(mode,center,0)<100.0f||
           toneFrequency(mode,center,kTones-1)>float(rate)/2.0f-100.0f) return 0;
        const std::size_t half=n/2, radius=n/8;
        const auto* x=two+half;
        Osc a(toneFrequency(mode,center,previous),rate);
        Osc b(toneFrequency(mode,center,current),rate);
        Fit totalA,totalB,leftA,leftB;
        // First pass: total sufficient statistics at both hypothesized
        // frequencies. Identical oscillators restart for the second pass.
        for(std::size_t i=0;i<n;++i) {
            const float v=float(x[i])/32768.0f;
            totalA.add(v,a.c,a.s);totalB.add(v,b.c,b.s);
            a.step();b.step();
        }
        a=Osc(toneFrequency(mode,center,previous),rate);
        b=Osc(toneFrequency(mode,center,current),rate);
        float best=1.0e30f,nominal=best;
        std::size_t split=half;
        for(std::size_t i=0;i<half+radius;++i) {
            const float v=float(x[i])/32768.0f;
            leftA.add(v,a.c,a.s);leftB.add(v,b.c,b.s);
            a.step();b.step();
            const auto idx=i+1;
            if(idx<half-radius) continue;
            const float error=leftA.error()+(totalB-leftB).error();
            if(idx==half) nominal=error;
            if(error<best) { best=error;split=idx; }
        }
        const float energy=totalA.variance();
        // Reject low energy, badly modelled cross-fades and noise, and
        // practically indistinguishable improvements around the nominal.
        if(!(energy>0.00001f)||!(best<0.24f*energy)||
           !std::isfinite(best)||!std::isfinite(nominal)) return 0;
        const int offset=int(split)-int(half);
        if(offset&&nominal-best<0.000015f*energy) return 0;
        if(observed_!=~0u) ++observed_;
        // Fractional correction is accumulated; clamp instantaneous slew.
        // n/64 permits at most 1.56% of a nominal symbol (at least one sample).
        // This is a conservative phase loop, not an estimate of UTC/baud.
        carry_+=0.35f*float(offset);
        const int limit=int(n/64)>0?int(n/64):1;
        const float bounded=std::fmax(float(-limit),std::fmin(float(limit),carry_));
        adjustment_=int(std::lround(bounded));
        carry_=bounded-float(adjustment_);
        return adjustment_;
    }
private:
    struct Osc {
        float c=1.0f,s=0.0f,dc,ds;
        Osc(float hz,uint32_t rate):
            dc(std::cos(2.0f*kPi*hz/float(rate))),ds(std::sin(2.0f*kPi*hz/float(rate))) {}
        void step() { const float q=c*dc-s*ds;s=s*dc+c*ds;c=q; }
    };
    struct Fit {
        float count=0,x=0,xx=0,c=0,s=0,cc=0,ss=0,cs=0,xc=0,xs=0;
        void add(float v,float a,float b) {
            count+=1;x+=v;xx+=v*v;c+=a;s+=b;cc+=a*a;ss+=b*b;cs+=a*b;
            xc+=v*a;xs+=v*b;
        }
        Fit operator-(const Fit& o) const {
            return {count-o.count,x-o.x,xx-o.xx,c-o.c,s-o.s,
                    cc-o.cc,ss-o.ss,cs-o.cs,xc-o.xc,xs-o.xs};
        }
        float variance() const { return count>0?std::fmax(0.0f,xx-x*x/count):0; }
        float error() const {
            if(count<4) return 1.0e30f;
            const float a=cc-c*c/count,b=ss-s*s/count,d=cs-c*s/count;
            const float u=xc-x*c/count,v=xs-x*s/count,det=a*b-d*d;
            if(!(det>0.00001f)) return 1.0e30f;
            const float fit=(b*u*u+a*v*v-2.0f*d*u*v)/det;
            return std::fmax(0.0f,variance()-fit);
        }
    };
    float carry_=0;
    int adjustment_=0;
    unsigned observed_=0;
};
} // namespace mfsk
