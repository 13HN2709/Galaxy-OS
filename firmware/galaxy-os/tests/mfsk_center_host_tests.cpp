#include "../src/digital/mfsk/MfskCenterSearch.h"
#include "../src/digital/mfsk/MfskSymbolTiming.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
using namespace mfsk;
static uint32_t rng=0x5ca56bd3;
static uint32_t next(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
struct Audio {
    Mode mode;uint32_t rate;std::size_t n;
    double phase=0.17;
    std::vector<int16_t> wave;
    std::vector<uint8_t> tones;
    Audio(Mode m,uint32_t r):mode(m),rate(r),n(samplesPerSymbol(m,r)){}
    void add(uint8_t tone,double offset,int amplitude=6800,int noise=800) {
        tones.push_back(tone);
        const double f=1500.0+(double(tone)-7.5+offset)*toneSpacing(mode);
        for(std::size_t i=0;i<n;++i) {
            phase+=6.283185307179586*f/rate;
            if(phase>6.283185307179586) phase-=6.283185307179586;
            wave.push_back(int16_t(std::lround(amplitude*std::sin(phase)+int(next()%unsigned(noise*2+1))-noise+250)));
        }
    }
};
static void check(Mode mode,uint32_t rate,double offset,unsigned phase) {
    Audio a(mode,rate);
    // Each group contains all tone indices in randomized order; later
    // timing is tested independently on the same continuing stream.
    uint8_t tones[16];for(unsigned i=0;i<16;++i) tones[i]=uint8_t(i);
    for(unsigned group=0;group<12;++group) {
        for(unsigned j=15;j>0;--j) std::swap(tones[j],tones[next()%(j+1)]);
        for(auto v:tones) a.add(v,offset,4800+int(next()%3200),1000);
    }
    CenterSearch search;SymbolTiming timing;SymbolMetrics m;
    assert(search.configure(mode,1500,rate));
    float hz=-123;unsigned found=0,lock=0,good=0;
    auto first=(phase*a.n)/8;
    for(std::size_t i=first;i<a.wave.size();++i) {
        if(!found) {
            if(!search.push(a.wave[i],hz)) { assert(hz==-123);continue; }
            found=1;
            // The first complete vote batch ends one hop later than the
            // old synchronous window, and all later batches stay aligned.
            assert(i-first+1>=a.n+CenterSearch::kWindows*(a.n/4));
            assert((i-first+1-a.n)%(CenterSearch::kWindows*(a.n/4))==0);
            const float err=std::fabs(hz-(1500.0f+float(offset)*toneSpacing(mode)))/toneSpacing(mode);
            if(err>0.08f||i-first>=100*a.n) std::fprintf(stderr,"center error %f mode %d offset %f phase %u found %f\n",err,int(mode),offset,phase,hz);
            assert(err<=0.08f&&i-first<100*a.n);
            assert(timing.configure(mode,hz,rate));
            continue;
        }
        auto e=timing.push(a.wave[i],m);
        if(e==TimingEvent::Acquired) ++lock;
        else if(e==TimingEvent::Symbol) {
            assert(lock==1);
            const auto end=i+1,rem=end%a.n;
            assert(std::min(rem,a.n-rem)<=a.n/8);
            assert(m.bestTone==a.tones[(end+a.n/2)/a.n-1]);++good;
        } else assert(e==TimingEvent::None);
    }
    if(!found||lock!=1||good<50) std::fprintf(stderr,"failed mode %d offset %f phase %u found %u lock %u good %u\n",int(mode),offset,phase,found,lock,good);
    assert(found&&lock==1&&good>=50);
    search.reset();hz=-99;
    for(std::size_t i=0;i<a.n-1;++i) assert(!search.push(32767,hz));
    assert(hz==-99);
}
static void reject(Mode mode,uint32_t rate) {
    for(unsigned k=0;k<10;++k) {
        Audio a(mode,rate);
        for(unsigned i=0;i<145;++i) {
            switch(k) {
            case 0:a.add(0,0,0,0);break;
            case 1:a.add(3,0);break;
            case 2:a.add(i%2?2:11,0);break;
            case 3:a.add(0,0,0,14000);break;
            case 4:a.add(0,0,0,14000);break;
            case 5:a.add(uint8_t(3+next()%10),0.23);break; // missing edges
            case 6:a.add(uint8_t(next()%16),4.5);break; // outside search
            case 7:a.add(uint8_t(1+next()%15),0.23);break; // one edge missing
            case 8:a.add(uint8_t(next()%16),i%2?0.25:-0.25);break; // incompatible lattices
            case 9:a.add(5,0,5000,100);break;
            }
        }
        if(k==4) for(std::size_t i=0;i<a.wave.size();i+=a.n/3) a.wave[i]=32767;
        if(k==9) {
            for(std::size_t i=0;i<a.wave.size();++i)
                a.wave[i]+=int16_t(std::lround(5000*std::sin(6.283185307179586*(1500.0+4.5*toneSpacing(mode))*double(i)/rate)));
        }
        CenterSearch s;assert(s.configure(mode,1500,rate));float hz=-44;
        for(auto x:a.wave) if(s.push(x,hz)) {std::fprintf(stderr,"false candidate %u mode %d hz %f\n",k,int(mode),hz);assert(false);}
        assert(hz==-44);
    }
    CenterSearch s;float hz=-12;
    assert(!s.configure(mode,0,rate));
    assert(!s.configure(mode,1500,8000));
    assert(!s.configure(mode,NAN,rate));
    for(unsigned i=0;i<1000;++i) assert(!s.push(32767,hz));
}
static void checkWorkBudget(Mode mode,uint32_t rate) {
    const auto n=samplesPerSymbol(mode,rate),hop=n/4;
    const unsigned limit=unsigned((CenterSearch::kGrid+hop-1)/hop);
    const float nominal=mode==Mode::Mfsk64&&rate==4000?1200.0f:1500.0f;
    CenterSearch search;assert(search.configure(mode,nominal,rate));float hz=-123;
    // Alternating high-energy samples cannot vote a valid MFSK lattice.
    // The first complete window freezes its data; subsequent exactly
    // hop samples account for each of the 171 bins once, without bursts.
    for(std::size_t i=0;i<n;++i) {
        assert(!search.push(i%2?10000:-10000,hz));
        assert(search.lastGridBins()==0);
    }
    unsigned total=0,maxBins=0;
    for(unsigned window=0;window<CenterSearch::kWindows*2;++window) {
        unsigned bins=0;
        for(std::size_t i=0;i<hop;++i) {
            assert(!search.push(i%2?10000:-10000,hz));
            const auto used=search.lastGridBins();
            assert(used<=limit&&used*n<=768);
            bins+=used;maxBins=std::max(maxBins,used);
        }
        assert(bins==CenterSearch::kGrid);
        total+=bins;
    }
    assert(total==2*CenterSearch::kWindows*CenterSearch::kGrid);
    // Reset while a frozen window is only partly evaluated. No stale
    // weighted samples, bins, votes or credit may escape the reset.
    for(std::size_t i=0;i<hop/2;++i)assert(!search.push(i%2?10000:-10000,hz));
    assert(search.lastGridBins()>0);
    search.reset();
    for(std::size_t i=0;i<n+hop*2;++i) {
        assert(!search.push(0,hz));assert(search.lastGridBins()==0);
    }
    assert(hz==-123);
    // Reconfigure from mid-search also resets all pending geometry.
    assert(search.configure(mode,nominal,rate));
    for(std::size_t i=0;i<n;++i) {
        assert(!search.push(i%2?10000:-10000,hz));
        assert(search.lastGridBins()==0);
    }
    for(std::size_t i=0;i<hop/2;++i)assert(!search.push(i%2?10000:-10000,hz));
    assert(!search.configure(mode,NAN,rate));
    for(std::size_t i=0;i<n+hop;++i) {
        assert(!search.push(32767,hz));assert(search.lastGridBins()==0);
    }
    assert(hz==-123);
    std::printf("MFSK center budget: %zu samples/window, max %u bins / %zu recurrences per push\n",n,maxBins,n*maxBins);
}
int main() {
    for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64})
        for(uint32_t rate:{4000u,6000u})checkWorkBudget(mode,rate);
    unsigned cases=0;
    for(auto mode:{Mode::Mfsk16,Mode::Mfsk32,Mode::Mfsk64}) {
        const uint32_t rate=mode==Mode::Mfsk64?6000:4000;
        for(double offset:{-2.85,-1.47,-0.63,0.0,0.31,1.63,2.85})
            for(unsigned phase:{0u,1u,2u,3u,4u,5u,6u,7u}) {check(mode,rate,offset,phase);++cases;}
        reject(mode,rate);
    }
    std::printf("MFSK audio center: %u acquisition-to-timing fixtures, 30 rejection fixtures; state=%zu B\n",cases,sizeof(CenterSearch));
}
