#include "../src/display/ats/RockyDxModel.h"
#include "../src/display/ats/AtsLayoutCatalog.h"
#include "../src/display/ats/AtsThemes.h"
#include <cassert>
#include <cstring>
#include <cstdio>

int main(){
  using namespace RockyDxModel;
  using namespace AtsLayouts;
  assert(geometryValid());
  assert(kDefault==Phys1cs&&RockyDx==12&&kCount==13);
  assert(!valid(13)&&normalize(255)==Phys1cs);
  assert(&layoutTheme(RockyDx,0)==&ROCKY_DX_THEME);
  for(uint8_t i=0;i<kCount;i++){
    assert(valid(i));
    for(uint8_t t=0;t<kThemeCount;t++)
      if(i!=Phys1cs&&(i!=RockyDx||t!=0))assert(&layoutTheme(i,t)==&themeAt(t));
  }
  char out[24];
  const struct {uint32_t kHz;int16_t bfo;bool fm,ssb,ready;const char* expected;} cases[]={
    {64000,0,true,false,true,"64.00"},{99800,0,true,false,true,"99.80"},
    {108000,0,true,false,true,"108.00"},{99805,0,true,false,true,"99.805"},
    {150,0,false,false,true,"150"},{30000,0,false,false,true,"30000"},
    {1842,-20,false,true,true,"1841.980"},{30000,16000,false,true,true,"30016.000"},
    {30000,-16000,false,true,true,"29984.000"},{100,1,false,true,true,"100.001"},
    {0,0,false,false,true,"--"},{99800,0,true,false,false,"--"}
  };
  for(auto c:cases){frequency(out,sizeof(out),c.kHz,c.bfo,c.fm,c.ssb,c.ready);assert(!strcmp(out,c.expected));}
  assert(marker(0,87500,108000)==-1&&marker(108001,87500,108000)==-1);
  assert(marker(5,5,5)==-1&&marker(5,6,3)==-1);
  assert(marker(87500,87500,108000)==kRulerLeft&&marker(108000,87500,108000)==kRulerRight);
  int previous=kRulerLeft;
  for(uint32_t k=64000;k<=108000;k+=10){int pos=marker(k,64000,108000);assert(pos>=previous&&pos<=kRulerRight);previous=pos;}
  for(int value=-1;value<=200;++value){
    assert(bar(value,100,190)>=0&&bar(value,100,190)<=190);
    assert(bar(value,50,190)>=0&&bar(value,50,190)<=190);
  }
  assert(bar(-1,100,190)==0&&bar(0,100,190)==0&&bar(50,100,190)==95&&bar(101,100,190)==190);
  for(int w=10;w<400;++w)for(int h=8;h<=64;h+=4){
    float s=scale(w,h,kFrequency.w-4,kFrequency.h-3);
    assert(s>0&&s<=2.5f&&s*w<=kFrequency.w-4+0.01f&&s*h<=kFrequency.h-3+0.01f);
  }
  puts("Rocky DX: 12 frequency cases, geometry, bounded bars, scale, menu IDs, theme isolation and ruler verified");
}
