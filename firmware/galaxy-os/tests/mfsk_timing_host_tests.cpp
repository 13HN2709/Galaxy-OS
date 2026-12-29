#include "../src/digital/mfsk/MfskSymbolTiming.h"
#include <cassert>
#include <cstdio>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
using namespace mfsk;
static uint32_t rng=0x9b7428d3;
static uint32_t random32(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
struct Audio {
    Mode mode;
    uint32_t rate;
    std::size_t n;
    double phase=0.3;
    std::vector<int16_t> waveform;
    std::vector<uint8_t> tones;
    Audio(Mode m,uint32_t r):mode(m),rate(r),n(samplesPerSymbol(m,r)){}
    void add(uint8_t tone,double offset=0,int amplitude=6200,int noise=500) {
        tones.push_back(tone);
        const double f=1500.0+(double(tone)-7.5)*double(toneSpacing(mode))+offset;
        for(std::size_t i=0;i<n;++i) {
            phase+=6.283185307179586*f/double(rate);
            if(phase>6.283185307179586) phase-=6.283185307179586;
            waveform.push_back(int16_t(std::lround(amplitude*std::sin(phase)+int(random32()%unsigned(noise*2+1))-noise+150.0)));
        }
    }
};
static void checkTiming(Mode mode,uint32_t rate,unsigned start,double shift) {
    Audio a(mode,rate);
    for(unsigned i=0;i<100;++i) {
        const auto tone=uint8_t(random32()%16);
        a.add(tone,shift*double(toneSpacing(mode)),4500+int(random32()%3600),800);
    }
    SymbolTiming timing;
    assert(timing.configure(mode,1500.0f,rate));
    SymbolMetrics m;
    unsigned acquired=0,ready=0,erasures=0;
    const auto n=a.n;
    for(std::size_t i=start;i<a.waveform.size();++i) {
        const auto e=timing.push(a.waveform[i],m);
        if(e==TimingEvent::Acquired) {
            assert(++acquired==1);
            assert(i-start<40*n);
        } else if(e==TimingEvent::Symbol||e==TimingEvent::Erasure) {
            assert(acquired==1 && timing.acquired());
            const std::size_t end=i+1,rem=end%n;
            const auto distance=std::min(rem,n-rem);
            if(distance>n/8) std::fprintf(stderr,"misaligned rate=%u start=%u shift=%f distance=%zu N=%zu\n",rate,start,shift,distance,n);
            assert(distance<=n/8);
            if(e==TimingEvent::Symbol) {
                const auto toneIndex=(end+n/2)/n-1;
                assert(toneIndex<a.tones.size() && m.bestTone==a.tones[toneIndex]);
                ++ready;
            } else ++erasures;
        } else assert(e!=TimingEvent::Lost);
    }
    assert(acquired==1&&ready>=60&&erasures==0);
    // Loss of evidence retires phase; downstream state must be reset.
    unsigned loss=0;
    for(std::size_t i=0;i<8*n;++i)
        if(timing.push(0,m)==TimingEvent::Lost) ++loss;
    assert(loss==1&&!timing.acquired());
    // Reacquire a new contiguous stream with a different phase.
    unsigned relocks=0,recovered=0;
    for(std::size_t i=(start+n/3+1)%n;i<a.waveform.size();++i) {
        const auto event=timing.push(a.waveform[i],m);
        if(event==TimingEvent::Acquired) ++relocks;
        else if(event==TimingEvent::Symbol) {
            assert(relocks==1);
            const auto end=i+1,rem=end%n;
            assert(std::min(rem,n-rem)<=n/8);
            assert(m.bestTone==a.tones[(end+n/2)/n-1]);
            ++recovered;
        } else assert(event==TimingEvent::None);
    }
    assert(relocks==1&&recovered>=60);
    timing.reset(); // explicit transport gap or retune
    for(std::size_t i=0;i<n-1;++i) assert(timing.push(32767,m)==TimingEvent::None);
}
static void checkReject(Mode mode,uint32_t rate) {
    SymbolTiming t;SymbolMetrics m;
    assert(t.configure(mode,1500.0f,rate));
    const auto n=samplesPerSymbol(mode,rate);
    for(unsigned kind=0;kind<5;++kind) {
        t.reset(); Audio a(mode,rate);
        for(unsigned i=0;i<100;++i) {
            if(kind==0) a.add(0,0,0,0);
            else if(kind==1) a.add(5,0,6200,500); // single carrier
            else if(kind==2) a.add(i%2?3:11,0,6200,500); // binary FSK
            else if(kind==3) a.add(0,0,0,12000); // wide noise
            else a.add(i%16,0,0,12000);
        }
        if(kind==4) for(std::size_t i=0;i<a.waveform.size();i+=n/3) a.waveform[i]=32767;
        for(auto x:a.waveform) assert(t.push(x,m)==TimingEvent::None);
        assert(!t.acquired());
    }
    assert(!t.configure(mode,0.0f,rate));
    for(unsigned i=0;i<1000;++i) assert(t.push(32767,m)==TimingEvent::None);
}
int main() {
    unsigned cases=0;
    for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
        const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
        const auto n=samplesPerSymbol(mode,rate);
        for(double shift:{-0.10,0.0,0.10})
            for(unsigned start:{0u,1u,unsigned(n/11),unsigned(n/5),unsigned(n/3),unsigned(n/2+3),unsigned(n-1)}) {
                checkTiming(mode,rate,start,shift);
                ++cases;
            }
        checkReject(mode,rate);
    }
    std::printf("MFSK timing: %u acquisition/loss/reacquisition fixtures, 15 no-lock fixtures; 8 phases, fixed known center; timing=%zu B\n",cases,sizeof(SymbolTiming));
}
