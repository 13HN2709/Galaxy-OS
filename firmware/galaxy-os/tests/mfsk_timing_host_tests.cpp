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
static void checkReject(Mode mode,uint32_t rate,bool clock=false) {
    SymbolTiming t;SymbolMetrics m;
    assert(t.configure(mode,1500.0f,rate));
    const auto n=samplesPerSymbol(mode,rate);
    for(unsigned kind=0;kind<5;++kind) {
        assert(t.configure(mode,1500.0f,rate,false,clock)); Audio a(mode,rate);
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
    assert(!t.configure(mode,0.0f,rate,false,clock));
    for(unsigned i=0;i<1000;++i) assert(t.push(32767,m)==TimingEvent::None);
}
static void checkClock(Mode mode,uint32_t rate,int ppm,unsigned start,bool track) {
 const size_t n=samplesPerSymbol(mode,rate);
 const double drift=1+ppm/1e6;
 const double center=1500/drift;
 const unsigned count=1200;
 std::vector<uint8_t> tones;
 std::vector<size_t> ends;
 std::vector<int16_t> audio;
 double phase=0.37;
 for(unsigned sym=0;sym<count;++sym){
  unsigned tone=random32()%16;tones.push_back(tone);
  size_t end=std::lround((sym+1)*n*drift);ends.push_back(end);
  double f=(1500+(double(tone)-7.5)*toneSpacing(mode))/drift;
  double amp=4500+random32()%3600;
  while(audio.size()<end){
   phase+=6.283185307179586*f/rate;if(phase>=6.283185307179586)phase-=6.283185307179586;
   audio.push_back(int16_t(std::lround(amp*std::cos(phase)+int(random32()%801)-400+150)));
  }
 }
 SymbolTiming t;SymbolMetrics m;assert(t.configure(mode,float(center),rate,track,true));
 unsigned locks=0,lost=0,errors=0,erasures=0,got=0,seq=0;int last=-1,phaseErr=0,adjTotal=0;double errTotal=0;
 for(size_t i=start;i<audio.size();++i){
  auto e=t.push(audio[i],m);
  if(e==TimingEvent::Acquired){++locks;continue;}
  if(e==TimingEvent::Lost){++lost;break;}
  if(e==TimingEvent::Symbol||e==TimingEvent::Erasure){
    size_t mid=i+1-n/2;
    int index=int(std::upper_bound(ends.begin(),ends.end(),mid)-ends.begin());
    if(index>=int(count)){++errors;continue;}
    int err=int(i+1)-int(ends[index]);phaseErr=std::max(phaseErr,std::abs(err));errTotal+=std::abs(err);
    if(last>=0&&index!=last+1)++seq;
    last=index;
    if(e==TimingEvent::Erasure)++erasures;else if(m.bestTone!=tones[index])++errors;
    ++got;const int adjustment=t.clockAdjustment();
    assert(std::abs(adjustment)<=std::max(1,int(n/64)));adjTotal+=adjustment;
  }
 }
 printf("baud=%5.3f track=%d ppm=%d start=%u locks=%u lost=%u got=%u errors=%u seq=%u erasures=%u maxErr=%d (avg %.2f) adj=%d obs=%u\n",double(toneSpacing(mode)),track,ppm,start,locks,lost,got,errors,seq,erasures,phaseErr,errTotal/std::max(1u,got),adjTotal,t.clockObservations());
 assert(locks==1&&!lost&&got>=1100&&!errors&&!seq&&!erasures);
 assert(phaseErr<=int(n/7));
 assert(t.clockObservations()>600);
 assert(std::abs(adjTotal-double(got)*n*ppm/1e6)<double(n)/4+5);
 unsigned loss=0;
 for(size_t i=0;i<8*n;++i)if(t.push(0,m)==TimingEvent::Lost)++loss;
 assert(loss==1&&!t.acquired()&&t.clockObservations()==0);
 for(size_t i=0;i<4*n;++i)assert(t.push(audio[i],m)==TimingEvent::None);
 assert(t.configure(mode,float(center),rate,track,true));
 for(size_t i=start;i<audio.size()&&i<start+80*n;++i) {
   if(t.push(audio[i],m)==TimingEvent::Acquired)break;
 }
 assert(t.acquired());
 t.reset();assert(!t.acquired());
 for(size_t i=0;i<4*n;++i)assert(t.push(audio[i],m)==TimingEvent::None);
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
    unsigned clockCases=0;
    ClockTracker direct;
    std::array<int16_t,2*384> invalid{};
    assert(direct.update(nullptr,256,Mode::Mfsk16,1500,4000,1,2)==0);
    assert(direct.update(invalid.data(),257,Mode::Mfsk16,1500,4000,1,2)==0);
    assert(direct.update(invalid.data(),256,Mode::Mfsk16,0,4000,1,2)==0);
    assert(direct.update(invalid.data(),256,Mode::Mfsk16,1500,4000,1,1)==0);
    assert(direct.update(invalid.data(),256,Mode::Mfsk16,1500,4000,1,2)==0);
    for(auto& x:invalid)x=int16_t(int(random32()%24001)-12000);
    assert(direct.update(invalid.data(),256,Mode::Mfsk16,1500,4000,1,2)==0);
    assert(direct.observations()==0);
    for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
        const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
        const auto n=samplesPerSymbol(mode,rate);
        for(int ppm:{-4000,-2000,-1000,0,1000,2000,4000})
            for(unsigned start:{0u,unsigned(n/3),unsigned(n-1)}) {
                checkClock(mode,rate,ppm,start,true);
                ++clockCases;
            }
        checkReject(mode,rate,true);
        checkClock(mode,rate,1000,unsigned(n/3),false); // clock-only opt-in
        ++clockCases;
    }
    std::printf("MFSK clock: %u long-stream fixtures, 1200 symbols each, +/-4000 ppm, no symbol skips/duplicates, 15 clock-mode no-lock fixtures, reset/loss verified\n",clockCases);
    std::printf("MFSK timing: %u acquisition/loss/reacquisition fixtures, 15 no-lock fixtures; 8 phases, fixed known center; timing=%zu B\n",cases,sizeof(SymbolTiming));
}
