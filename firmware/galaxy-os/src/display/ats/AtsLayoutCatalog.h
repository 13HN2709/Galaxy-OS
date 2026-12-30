#pragma once
#include <stdint.h>
namespace AtsLayouts {
enum Id:uint8_t { Original=0,SMeter=1,NewUI=2,Waterfall=3,Clean=4,TEF6686=5,TinyRadio=6,HJB=7,DAB=8,NeonBars=9,Phys1cs=10,LiveWaterfallTest=11,RockyDx=12 };
constexpr uint8_t kCount=13,kThemeCount=11,kDefault=Phys1cs;
inline bool valid(uint8_t id){return id<kCount;}
inline uint8_t normalize(uint8_t id){return valid(id)?id:kDefault;}
inline uint8_t effective(uint8_t id,bool fm){return normalize(id)==DAB&&!fm?static_cast<uint8_t>(Phys1cs):normalize(id);}
inline uint8_t migrateFM(uint8_t old){
  switch(old){case 0:return DAB;case 1:return HJB;case 2:return TEF6686;case 4:return Waterfall;case 5:return NeonBars;default:return kDefault;}
}
inline uint8_t migrateTheme(uint8_t old){return old==2?4:0;}
inline uint8_t normalizeTheme(uint8_t id){return id<kThemeCount?id:0;}
// The last (finest) editable digit follows the live receiver step.
// Higher digits remain independent coarse decade controls.
inline uint32_t physStepKHz(uint8_t area,bool fm,uint16_t activeStepKHz=0){
  constexpr uint32_t steps[]={10000,1000,100,10,1};
  if(area<1||area>5)return 0;
  if(area==5&&activeStepKHz)return activeStepKHz;
  return steps[area-1]*(fm?10U:1U);
}
// Preserve the Physics editor's existing no-wrap behavior at band limits.
// A rejected turn leaves the caller's target unchanged.
inline bool physTuneTarget(uint8_t area,bool fm,uint16_t activeStepKHz,
                           uint32_t frequencyKHz,int16_t delta,
                           uint32_t minimumKHz,uint32_t maximumKHz,uint32_t& targetKHz){
  const uint32_t step=physStepKHz(area,fm,activeStepKHz);
  if(!step||!delta||minimumKHz>maximumKHz)return false;
  const int64_t next=static_cast<int64_t>(frequencyKHz)+static_cast<int64_t>(delta)*step;
  if(next<minimumKHz||next>maximumKHz)return false;
  targetKHz=static_cast<uint32_t>(next);
  return true;
}
inline uint8_t nextPhysArea(uint8_t area,int16_t delta){int i=(static_cast<int>(area)+delta)%7;return static_cast<uint8_t>(i<0?i+7:i);}
}
