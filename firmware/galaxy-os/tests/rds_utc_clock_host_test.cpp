#include "../src/system/RdsUtcClock.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace RdsUtcClock;
namespace {
int checked=0;
void check(bool ok){assert(ok);++checked;}
struct Blocks {uint16_t b,c,d;};
Blocks ct(int64_t epoch,unsigned offset=0,bool negative=false){
  const uint32_t mjd=static_cast<uint32_t>(epoch/86400+40587);
  const unsigned hour=static_cast<unsigned>((epoch%86400)/3600);
  const unsigned minute=static_cast<unsigned>((epoch%3600)/60);
  return {static_cast<uint16_t>(0x4000|(mjd>>15)),static_cast<uint16_t>((mjd<<1)|(hour>>4)),
          static_cast<uint16_t>((hour&15u)<<12|minute<<6|(negative?32u:0u)|offset)};
}
Sample sample(int64_t epoch,uint32_t ms,uint16_t pi=0xD399){return {epoch,ms,pi};}
bool take(Gate& gate,const Sample& s,uint32_t now,int64_t& out,uint32_t generation=1,uint16_t pi=0xD399,bool allowed=true,uint32_t freq=95400){
  return gate.observe(s,now,freq,generation,pi,allowed,out);
}
}
int main(){
  const int64_t midnight=1798588800LL; // 2026-12-30 00:00 UTC
  const int64_t before=midnight-60;
  int64_t v=0;
  // Positive/negative offsets and midnight rollover must never shift UTC.
  for(int64_t epoch : {before,midnight,midnight+12*3600+34*60,kMinEpoch,kMaxEpoch-60}){
    for(unsigned offset=0;offset<=24;++offset){
      for(bool negative : {false,true}){
        auto x=ct(epoch,offset,negative);
        check(decode(x.b,x.c,x.d,v)&&v==epoch);
      }
    }
  }
  auto x=ct(midnight);
  check(!decode(x.b|0x0800,x.c,x.d,v)); // 4B
  check(!decode(0,x.c,x.d,v));        // other groups
  check(!decode(x.b,x.c,static_cast<uint16_t>(x.d|0x0FC0),v)); // minute 63
  check(!decode(x.b,x.c,static_cast<uint16_t>(x.d|25),v));
  x=ct(kMinEpoch-60);check(!decode(x.b,x.c,x.d,v));
  x=ct(kMaxEpoch);check(!decode(x.b,x.c,x.d,v));
  x=ct(midnight);check(!decode(x.b,static_cast<uint16_t>(x.c|1u),static_cast<uint16_t>(x.d|0x8000),v)); // hour 24
  Gate g;
  check(!take(g,sample(before,1000),1002,v));
  check(!take(g,sample(before,1010),1010,v)); // duplicate minute
  check(!take(g,{},50000,v));              // no CT between minutes
  check(take(g,sample(midnight,61000),61014,v)&&v==midnight*1000+14);
  check(!take(g,sample(midnight,61030),61030,v));
  g.reset();
  check(!take(g,sample(midnight,1000),1000,v));
  check(!take(g,sample(midnight+60,61000),61501,v)); // stale
  check(!take(g,sample(midnight+120,121000),121001,v));
  check(take(g,sample(midnight+180,181000),181001,v));
  g.reset();
  check(!take(g,sample(midnight,1000),1000,v));
  check(!take(g,sample(midnight+60,62001),62001,v)); // >61 s
  check(take(g,sample(midnight+120,122001),122001,v));
  g.reset();
  check(!take(g,sample(midnight,1000),1000,v));
  check(!take(g,sample(midnight+60,61000),61000,v,2)); // retune
  check(take(g,sample(midnight+120,121000),121000,v,2));
  g.reset();
  check(!take(g,sample(midnight,1000),1000,v));
  check(!take(g,{},2000,v,1,0xD399,false)); // active decoder/menu
  check(!take(g,sample(midnight+60,61000),61000,v));
  check(!take(g,sample(midnight+120,121000,0xABCD),121000,v,1,0xABCD));
  check(take(g,sample(midnight+180,181000,0xABCD),181000,v,1,0xABCD));
  g.reset();
  check(!take(g,sample(midnight,1000),1000,v));
  check(!take(g,sample(midnight+60,61000),61000,v,1,0xD399,true,100000)); // different frequency
  check(!take(g,sample(midnight+120,121000),121000,v,1,0xD399,true,95400)); // back
  check(take(g,sample(midnight+180,181000),181000,v));
  g.reset();
  check(!take(g,sample(midnight,0xFFFFFF00u),0xFFFFFF01u,v));
  const uint32_t wrapped=static_cast<uint32_t>(0xFFFFFF00u+60000u);
  check(take(g,sample(midnight+60,wrapped),wrapped+10u,v)&&v==(midnight+60)*1000LL+10);
  check(maySet(false,false,false,0,0,midnight*1000));
  check(!maySet(false,false,true,0,0,midnight*1000));
  check(!maySet(true,false,false,kRefreshMs,10000,10500));
  check(!maySet(true,true,true,kRefreshMs,10000,10500));
  check(!maySet(true,true,false,kRefreshMs-1,10000,10500));
  check(!maySet(true,true,false,kRefreshMs,10000,10100));
  check(!maySet(true,true,false,kRefreshMs,10000,12001));
  check(!maySet(true,true,false,kRefreshMs,10000,7999));
  check(maySet(true,true,false,kRefreshMs,10000,10500));
  check(maySet(true,true,false,kRefreshMs,10000,9500));
  std::printf("RDS UTC host: %d checks passed\n",checked);
}
