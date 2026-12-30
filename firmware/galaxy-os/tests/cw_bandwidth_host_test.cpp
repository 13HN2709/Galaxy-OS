#include "../src/cw/CwBandwidth.h"
#include "../src/menus/MenuModelCatalog.h"
#include "../src/locale/DecoderText.h"
#include <cassert>
#include <cstring>
#include <cstdio>

struct Radio {
  uint8_t choice=4;
  unsigned sets=0,stored=0;
  bool ready=true,fail=false;
  bool isReady()const{return ready;}
  uint8_t ssbBandwidthChoice()const{return choice;}
  bool setBandwidthChoice(uint8_t wanted){
    if(fail)return false;
    assert(wanted<CwBandwidth::kHardwareCount);choice=wanted;++sets;return true;
  }
  bool setSsbBandwidthChoice(uint8_t wanted){
    if(fail)return false;
    assert(wanted<CwBandwidth::kHardwareCount);choice=wanted;++stored;return true;
  }
};
int main(){
  using namespace CwBandwidth;
  static_assert(kSelectable==4);
  for(uint8_t i=0;i<kHardwareCount;++i){
    assert(MiniOsMenu::kSsbBandwidth[i+1].value==i);
    assert(std::strcmp(label(i),MiniOsMenu::kSsbBandwidth[i+1].label)==0);
  }
  assert(std::strcmp(label(255),"--")==0);
  assert(next(4,1)==3&&next(5,-1)==3&&next(5,0)==5);
  for(uint8_t i=0;i<kSelectable;++i){
    assert(next(i,INT16_MIN)==0&&next(i,INT16_MAX)==3);
    assert(next(i,0)==i);
  }
  Session filter;Radio radio;
  filter.begin(radio.choice);
  assert(filter.edit(radio,false,1)==Result::RequiresSsb&&radio.sets==0);
  assert(filter.edit(radio,true,1)==Result::Applied&&radio.choice==3);
  assert(filter.edit(radio,true,-1)==Result::Applied&&radio.choice==2);
  assert(filter.edit(radio,true,-1)==Result::Applied&&radio.choice==1);
  assert(filter.edit(radio,true,-1)==Result::Applied&&radio.choice==0);
  auto calls=radio.sets;assert(filter.edit(radio,true,-1)==Result::Unchanged&&radio.sets==calls);
  // Return the previous wide radio selection on decoder exit.
  assert(filter.restore(radio,true)&&radio.choice==4&&radio.sets==calls+1);
  assert(filter.restore(radio,true)&&radio.sets==calls+1);
  // Failure is reported, not accepted; restore can be retried.
  filter.begin(radio.choice);radio.fail=true;calls=radio.sets;
  assert(filter.edit(radio,true,-1)==Result::Failed&&radio.choice==4&&radio.sets==calls);
  radio.fail=false;assert(filter.edit(radio,true,-1)==Result::Applied);
  radio.fail=true;assert(!filter.restore(radio,true));
  radio.fail=false;assert(filter.restore(radio,true)&&radio.choice==4);
  // In a committed preset the new filter becomes the baseline; no restore
  // to the old radio selection. Preview cancel leaves the saved baseline.
  filter.begin(radio.choice);assert(filter.edit(radio,true,-1)==Result::Applied&&radio.choice==3);
  radio.choice=0;filter.begin(radio.choice);assert(filter.edit(radio,true,2)==Result::Applied&&radio.choice==2);
  radio.choice=1;radio.choice=2; // temporary preset preview then cancel
  assert(filter.restore(radio,true)&&radio.choice==0);
  // If the caller is no longer in SSB, only restore the saved SSB choice.
  filter.begin(0);assert(filter.edit(radio,true,2)==Result::Applied);
  assert(filter.restore(radio,false)&&radio.choice==0&&radio.stored==1);
  filter.begin(0);assert(filter.edit(radio,true,1)==Result::Applied);
  assert(filter.edit(radio,true,-1)==Result::Applied&&radio.choice==0);
  calls=radio.sets;assert(filter.restore(radio,true)&&radio.sets==calls);
  assert(std::strcmp(GalaxyLocale::DecoderText::error("CW BANDWIDTH FAILED"),GalaxyLocale::DecoderText::ErrCWBandwidth)==0);
  assert(std::strcmp(GalaxyLocale::DecoderText::error("CW BANDWIDTH REQUIRES SSB"),GalaxyLocale::DecoderText::ErrCWBandwidthSsb)==0);
  assert(std::strcmp(GalaxyLocale::DecoderText::error("CW BANDWIDTH RESTORE FAILED"),GalaxyLocale::DecoderText::ErrCWBandwidthRestore)==0);
  std::puts("CW bandwidth menu: existing filter mapping, four narrow choices, SSB guard, preset baseline, failure/retry and restoration passed");
}
