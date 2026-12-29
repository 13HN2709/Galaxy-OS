#include "../src/digital/mfsk/MfskSymbolTiming.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <vector>
using namespace mfsk;
static uint32_t rng=0x94ad23c1;
static uint32_t random32(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
struct Audio {
    Mode mode;uint32_t rate;std::size_t n;
    double phase=0.34;
    std::vector<int16_t> wave;std::vector<uint8_t> tones;
    std::vector<double> offsets;
    Audio(Mode m,uint32_t r):mode(m),rate(r),n(samplesPerSymbol(m,r)){}
    void add(uint8_t tone,double offset,int amplitude=6800,int noise=800) {
        tones.push_back(tone);offsets.push_back(offset);
        const double f=1500.0+(double(tone)-7.5+offset)*toneSpacing(mode);
        for(std::size_t i=0;i<n;++i) {
            phase+=6.283185307179586*f/rate;
            if(phase>6.283185307179586) phase-=6.283185307179586;
            wave.push_back(int16_t(std::lround(amplitude*std::sin(phase)+int(random32()%unsigned(noise*2+1))-noise+250)));
        }
    }
};
static void drift(Mode mode,uint32_t rate,double direction,unsigned phase) {
    Audio a(mode,rate);
    for(unsigned i=0;i<420;++i) {
        double shift=0.04;
        if(i>=48&&i<228) shift+=direction*(i-48)*0.0075;
        else if(i>=228) shift+=direction*1.35-direction*double(i-228)*0.006;
        a.add(uint8_t(random32()%16),shift,5000+int(random32()%3000),700);
    }
    SymbolTiming timing;SymbolMetrics m;
    assert(timing.configure(mode,1500,rate,true));
    const auto n=a.n;
    unsigned locks=0,count=0,erased=0;
    float prior=1500;
    for(std::size_t i=phase*n/8;i<a.wave.size();++i) {
        const auto event=timing.push(a.wave[i],m);
        if(event==TimingEvent::Acquired) ++locks;
        else if(event==TimingEvent::Symbol) {
            assert(locks==1);
            const auto end=i+1,rem=end%n;
            assert(std::min(rem,n-rem)<=n/8);
            const auto k=(end+n/2)/n-1;
            const auto err=std::fabs(timing.centerHz()-(1500.0f+float(a.offsets[k])*toneSpacing(mode)))/toneSpacing(mode);
            if(m.bestTone!=a.tones[k]||err>0.17f) std::fprintf(stderr,"mis-track mode %d phase %u dir %.0f k %zu tone %u/%u error %f\n",int(mode),phase,direction,k,m.bestTone,a.tones[k],err);
            assert(m.bestTone==a.tones[k]&&err<=0.17f);
            assert(std::fabs(timing.centerHz()-prior)<=0.026f*toneSpacing(mode));
            prior=timing.centerHz();
            ++count;
        } else if(event==TimingEvent::Erasure) ++erased;
        else assert(event==TimingEvent::None);
    }
    assert(locks==1&&count>=370&&erased<=3);
    unsigned lost=0;
    for(std::size_t i=0;i<8*n;++i)
        if(timing.push(0,m)==TimingEvent::Lost) ++lost;
    assert(lost==1&&!timing.acquired()&&timing.centerHz()==1500);
    for(auto x:a.wave) assert(timing.push(x,m)==TimingEvent::None);
    assert(timing.configure(mode,1500,rate,true));
    unsigned relocks=0;
    for(std::size_t i=0;i<100*n;++i) if(timing.push(a.wave[i],m)==TimingEvent::Acquired) ++relocks;
    assert(relocks==1);
}
static void overTravel(Mode mode,uint32_t rate,double direction) {
    Audio a(mode,rate);
    for(unsigned i=0;i<460;++i) {
        const double offset=i<48?0.0:direction*(i-48)*0.0075;
        a.add(uint8_t(random32()%16),offset,6800,300);
    }
    SymbolTiming timing;SymbolMetrics m;
    assert(timing.configure(mode,1500,rate,true));
    unsigned locks=0,lost=0;
    for(std::size_t i=0;i<a.wave.size();++i) {
        const auto e=timing.push(a.wave[i],m);
        if(e==TimingEvent::Acquired) ++locks;
        else if(e==TimingEvent::Lost) {
            assert(i>250*a.n&&i<360*a.n);++lost;
        }
        else if(e==TimingEvent::Symbol) {
            assert(lost==0);
            assert(std::fabs(timing.centerHz()-1500)<=2.0f*toneSpacing(mode));
        } else if(lost) assert(e==TimingEvent::None);
    }
    assert(locks==1&&lost==1&&!timing.acquired());
}
static void transient(Mode mode,uint32_t rate) {
    Audio a(mode,rate);
    for(unsigned i=0;i<200;++i) {
        const double offset=i<48?0.0:0.004*double(i-48);
        a.add(uint8_t(random32()%16),offset,(i>=100&&i<103)?0:6500,300);
    }
    SymbolTiming timing;SymbolMetrics m;
    assert(timing.configure(mode,1500,rate,true));
    unsigned locks=0,erasures=0,after=0;
    for(std::size_t i=0;i<a.wave.size();++i) {
        const auto e=timing.push(a.wave[i],m);
        if(e==TimingEvent::Acquired) ++locks;
        else if(e==TimingEvent::Erasure) ++erasures;
        else if(e==TimingEvent::Symbol) {
            const auto idx=(i+1+a.n/2)/a.n-1;
            assert(m.bestTone==a.tones[idx]);
            if(idx>=103) ++after;
        } else assert(e==TimingEvent::None);
    }
    assert(locks==1&&erasures>=3&&erasures<=4&&after>=95);
}
static void reject(Mode mode,uint32_t rate) {
    const auto n=samplesPerSymbol(mode,rate);
    // Loss/explicit gap must not retain a stale estimate.
    Audio a(mode,rate);for(unsigned i=0;i<100;++i) a.add(uint8_t(random32()%16),0.11);
    SymbolTiming t;SymbolMetrics m;
    assert(t.configure(mode,1500,rate,true));
    for(auto x:a.wave) t.push(x,m);
    assert(t.acquired()&&std::fabs(t.centerHz()-1500)>0.05f*toneSpacing(mode));
    t.reset();assert(!t.acquired()&&t.centerHz()==1500);
    for(std::size_t i=0;i<n-1;++i) assert(t.push(32767,m)==TimingEvent::None);
    FrequencyTracker f;ToneBank bank;
    assert(f.configure(mode,1500,rate));assert(bank.configure(mode,1500,rate));
    const std::vector<int16_t> silence(n,0);
    assert(!f.update(silence.data(),n,bank.analyse(silence.data(),n)));
    assert(!f.update(nullptr,n,SymbolMetrics{}));
    assert(!f.update(silence.data(),n-1,SymbolMetrics{}));
    assert(f.centerHz()==1500);
    // An independent caller's false or out-of-range bestTone is rejected.
    SymbolMetrics fake;fake.valid=true;fake.peakFraction=.4;fake.dominance=10;fake.bestTone=255;
    assert(!f.update(silence.data(),n,fake));
    assert(!f.configure(mode,0,rate));
    assert(!t.configure(mode,0,rate,true));
    for(std::size_t i=0;i<n*3;++i) assert(t.push(32767,m)==TimingEvent::None);
}
int main() {
    unsigned cases=0;
    for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
        const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
        for(double direction:{-1.0,1.0}) for(unsigned phase=0;phase<8;++phase)
            {drift(mode,rate,direction,phase);++cases;}
        for(double direction:{-1.0,1.0}) overTravel(mode,rate,direction);
        transient(mode,rate);
        reject(mode,rate);
    }
    std::printf("MFSK tracking: %u drifting-stream fixtures, 6 over-travel fixtures, 3 short-fade fixtures, loss/reset/invalid gates; tracker=%zu B timing=%zu B\n",cases,sizeof(FrequencyTracker),sizeof(SymbolTiming));
}
