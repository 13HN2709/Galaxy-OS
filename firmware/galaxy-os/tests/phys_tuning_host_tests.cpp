#include "../src/display/ats/AtsLayoutCatalog.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace AtsLayouts;
static uint32_t turn(uint8_t area,bool fm,uint16_t step,uint32_t start,int16_t detents,
                     uint32_t minimum,uint32_t maximum) {
    uint32_t target=0;
    assert(physTuneTarget(area,fm,step,start,detents,minimum,maximum,target));
    return target;
}
static void blocked(uint8_t area,bool fm,uint16_t step,uint32_t start,int16_t detents,
                    uint32_t minimum,uint32_t maximum) {
    uint32_t target=123456;
    assert(!physTuneTarget(area,fm,step,start,detents,minimum,maximum,target));
    assert(target==123456);
}
int main() {
    // Exact reported field test: change from 1 kHz to 5 kHz and turn both ways.
    uint32_t freq=7030;
    assert(turn(5,false,1,freq,1,7000,7300)==7031);
    freq=turn(5,false,5,freq,1,7000,7300);assert(freq==7035);
    freq=turn(5,false,5,freq,1,7000,7300);assert(freq==7040);
    freq=turn(5,false,5,freq,-1,7000,7300);assert(freq==7035);
    assert(turn(5,false,5,freq,-1,7000,7300)==7030);
    // AM/USB/LSB use identical kHz carrier units; BFO untouched.
    unsigned cases=0;
    for(uint16_t step:{1,5,9,10}) for(int16_t d:{-3,-1,1,3}) {
        assert(turn(5,false,step,7030,d,7000,7300)==uint32_t(7030+d*step));
        ++cases;
    }
    for(uint16_t step:{10,50,100,200,1000}) for(int16_t d:{-3,-1,1,3}) {
        assert(turn(5,true,step,95400,d,87500,108000)==uint32_t(95400+d*step));
        ++cases;
    }
    assert(turn(5,true,50,95400,1,87500,108000)==95450);
    assert(turn(5,false,5,7031,1,7000,7300)==7036); // no implicit grid snap
    for(bool fm:{false,true}) {
        constexpr uint32_t coarse[]={10000,1000,100,10};
        for(uint8_t area=1;area<=4;++area)
            assert(physStepKHz(area,fm,200)==coarse[area-1]*(fm?10:1));
        assert(physStepKHz(0,fm,5)==0&&physStepKHz(6,fm,5)==0);
        assert(physStepKHz(5,fm,0)==(fm?10u:1u));
    }
    blocked(0,false,5,7030,1,7000,7300);
    blocked(6,false,5,7030,1,7000,7300);
    blocked(5,false,5,7030,0,7000,7300);
    blocked(5,false,5,7300,1,7000,7300);
    blocked(5,false,5,7000,-1,7000,7300);
    blocked(5,true,100,108000,1,87500,108000);
    blocked(5,true,100,87500,-1,87500,108000);
    blocked(1,false,10,7030,std::numeric_limits<int16_t>::min(),7000,7300);
    blocked(5,false,5,7030,1,7300,7000);
    assert(turn(5,false,5,7295,1,7000,7300)==7300);
    assert(turn(5,false,5,7005,-1,7000,7300)==7000);
    std::printf("Physics tuning: 7030 -> 7035 -> 7040 -> 7035 -> 7030; %u configured-step/detent cases, coarse fields and band limits verified\n",cases);
}
