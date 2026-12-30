#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

namespace RockyDxModel {
struct Rect { int x,y,w,h; };
constexpr Rect kHeader{4,0,312,17}, kFrequency{6,38,235,46}, kUnit{245,38,69,46};
constexpr Rect kChips[]={{4,19,44,17},{51,19,60,17},{114,19,65,17},{182,19,75,17},{260,19,56,17}};
constexpr Rect kStation{6,86,308,20}, kRssi{53,111,190,7}, kSnr{53,125,190,7};
constexpr int kRulerLeft=8,kRulerRight=311,kRulerY=156;
constexpr bool inside(Rect r){return r.x>=0&&r.y>=0&&r.w>0&&r.h>0&&r.x+r.w<=320&&r.y+r.h<=170;}
constexpr bool disjoint(Rect a,Rect b){return a.x+a.w<=b.x||b.x+b.w<=a.x||a.y+a.h<=b.y||b.y+b.h<=a.y;}
constexpr bool geometryValid(){
  if(!inside(kHeader)||!inside(kFrequency)||!inside(kUnit)||!inside(kStation)||!inside(kRssi)||!inside(kSnr))return false;
  const Rect regions[]={kHeader,kFrequency,kUnit,kStation,kRssi,kSnr};
  for(size_t i=0;i<sizeof(regions)/sizeof(regions[0]);++i)
    for(size_t j=i+1;j<sizeof(regions)/sizeof(regions[0]);++j)
      if(!disjoint(regions[i],regions[j]))return false;
  for(size_t i=0;i<sizeof(kChips)/sizeof(kChips[0]);++i){
    if(!inside(kChips[i]))return false;
    for(Rect r:regions)if(!disjoint(r,kChips[i]))return false;
    for(size_t j=i+1;j<sizeof(kChips)/sizeof(kChips[0]);++j)
      if(!disjoint(kChips[i],kChips[j]))return false;
  }
  return kRulerLeft>=0&&kRulerRight<320&&kRulerY+8<170;
}
static_assert(geometryValid(),"Rocky DX layout must fit 320 x 170");
inline void frequency(char* out,size_t n,uint32_t kHz,int16_t bfo,bool fm,bool ssb,bool ready){
  if(!ready||!kHz){snprintf(out,n,"--");return;}
  if(fm){
    // Receivers tune in 10 kHz increments. Keep exact 1 kHz precision
    // if a future region exposes it, without a rounded false frequency.
    if(kHz%10)snprintf(out,n,"%lu.%03lu",(unsigned long)(kHz/1000),(unsigned long)(kHz%1000));
    else snprintf(out,n,"%lu.%02lu",(unsigned long)(kHz/1000),(unsigned long)((kHz%1000)/10));
  }else if(ssb){
    const int64_t hz=int64_t(kHz)*1000+bfo;
    if(hz<0){snprintf(out,n,"--");return;}
    snprintf(out,n,"%lu.%03lu",(unsigned long)(hz/1000),(unsigned long)(hz%1000));
  }else snprintf(out,n,"%lu",(unsigned long)kHz);
}
inline int bar(int value,int full,int width){
  if(value<=0||full<=0||width<=0)return 0;
  if(value>=full)return width;
  return int(int64_t(value)*width/full);
}
inline int marker(uint32_t f,uint32_t lo,uint32_t hi){
  if(hi<=lo || f<lo || f>hi)return -1;
  return kRulerLeft+int(uint64_t(f-lo)*(kRulerRight-kRulerLeft)/(hi-lo));
}
inline float scale(int textW,int textH,int w,int h){
  if(textW<=0||textH<=0||w<=0||h<=0)return 1.f;
  const float a=float(w)/textW,b=float(h)/textH;
  const float fit=a<b?a:b;
  return fit<2.5f?fit:2.5f;
}
}
