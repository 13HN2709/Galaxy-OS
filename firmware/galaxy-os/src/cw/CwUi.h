#pragma once
#include "CwSession.h"
#include "CwPageLayout.h"
#include "CwMenuUi.h"
#include "../locale/DecoderText.h"
namespace CwUi {
template<class Canvas> void drawHeader(Canvas& c,const CwSession::View& v){
  constexpr uint16_t bg=0x0000,cyan=0x07FF;
  char frequency[24],counter[16],pitch[36],timing[64],mark[8],gap[8],speed[8];
  // Radio snapshot is integral kHz; the decimal display is therefore MHz.
  snprintf(frequency,sizeof(frequency),"%lu.%03lu",static_cast<unsigned long>(v.frequency/1000),static_cast<unsigned long>(v.frequency%1000));
  c.setTextColor(0xFFFF,bg);c.setTextDatum(TL_DATUM);
  const int fw=c.drawString(frequency,8,5,&lgfx::fonts::Orbitron_Light_24);
  c.setFont(&lgfx::fonts::Font0);c.setTextColor(cyan,bg);
  const int unitX=8+fw+4;const int unitW=c.textWidth("MHz");c.drawString("MHz",unitX,15);
  const int left=unitX+unitW+5;
  snprintf(counter,sizeof(counter),"TXT %03u",static_cast<unsigned>(v.text?strlen(v.text):0));
  c.setFont(&lgfx::fonts::Font2);
  if(311-c.textWidth(counter)-left<65)c.setFont(&lgfx::fonts::Font0);
  const int counterLeft=311-c.textWidth(counter);
  c.setTextDatum(TR_DATUM);c.drawString(counter,311,1);
  const auto status=CwQuality::reception(v.qualityFresh,v.toneLock,v.timingReady,v.timingReady);
  if(left+12<counterLeft){c.fillRect(left,3,9,9,CwQuality::color(status));}
  if(v.toneLock&&v.pitchHz)snprintf(pitch,sizeof(pitch),"%u Hz Q%u",static_cast<unsigned>(v.pitchHz),static_cast<unsigned>(v.quality));
  else if(v.qualityFresh)snprintf(pitch,sizeof(pitch),"-- Hz Q%u",static_cast<unsigned>(v.quality));
  else snprintf(pitch,sizeof(pitch),"-- Hz Q--");
  c.setTextDatum(TL_DATUM);
  if(counterLeft>left+16)GalaxyLocale::Font::drawFit(c,pitch,left+13,1,counterLeft-left-15,&lgfx::fonts::Font2);
  if(v.qualityFresh&&v.wpm>0)snprintf(speed,sizeof(speed),"%d",v.wpm);else snprintf(speed,sizeof(speed),"--");
  if(v.qualityFresh&&v.lastMarkMs)snprintf(mark,sizeof(mark),"%u",static_cast<unsigned>(v.lastMarkMs));else snprintf(mark,sizeof(mark),"--");
  if(v.qualityFresh&&v.lastGapMs)snprintf(gap,sizeof(gap),"%u",static_cast<unsigned>(v.lastGapMs));else snprintf(gap,sizeof(gap),"--");
  snprintf(timing,sizeof(timing),"%s WPM M%s P%s ms",speed,mark,gap);
  if(left<311)GalaxyLocale::Font::drawFit(c,timing,left,17,311-left,&lgfx::fonts::Font2);
}
template<class Canvas> void drawQualityMeter(Canvas& c,const CwSession::View& v){
  constexpr uint16_t bg=0x0000,blue=0x001F,cyan=0x07FF;
  c.fillRect(8,34,304,12,bg);c.drawRect(8,34,304,12,blue);
  c.fillRect(9,35,302,10,0x2104);
  const unsigned q=v.qualityFresh?v.quality:0;
  const int width=static_cast<int>(302u*(q>100?100:q)/100u);
  if(width)c.fillRect(9,35,width,10,cyan);
}
template<class Canvas> void draw(Canvas& c,const CwSession::View& v){
  using namespace CwSession;
  if(v.stage!=Stage::Active){
    c.fillScreen(0);c.drawRect(8,8,304,154,0x001F);
    c.setTextDatum(MC_DATUM);c.setTextColor(0x07FF);c.setFont(&lgfx::fonts::Font2);
    GalaxyLocale::Font::drawFit(c,v.stage==Stage::Starting?GalaxyLocale::DecoderText::CwStarting:v.stage==Stage::Closing?GalaxyLocale::DecoderText::CwStopping:GalaxyLocale::DecoderText::CwError,160,43,288,&lgfx::fonts::Font2);
    c.setTextColor(0xFFFF);GalaxyLocale::Font::drawFit(c,v.stage==Stage::Error?GalaxyLocale::DecoderText::error(v.error):v.stage==Stage::Starting?GalaxyLocale::DecoderText::WaitAudioWifi:GalaxyLocale::DecoderText::RestoreReceiver,160,78,288,&lgfx::fonts::Font2);
    c.setTextColor(0x07FF);GalaxyLocale::Font::drawFit(c,v.stage==Stage::Error?GalaxyLocale::DecoderText::RetryClose:GalaxyLocale::DecoderText::LongExit,160,144,288,&lgfx::fonts::Font2);return;
  }
  CwPageLayout::draw(c,v.frequency,"",v.text,GalaxyLocale::DecoderText::WaitCw,0,100,v.spectrum?v.bins:nullptr,true,false);
  drawHeader(c,v);
  if(!v.spectrum)drawQualityMeter(c,v);
  c.setTextDatum(MC_DATUM);c.setTextColor(0x07FF);c.setFont(&lgfx::fonts::Font2);
  char tuneStatus[100];snprintf(tuneStatus,sizeof(tuneStatus),GalaxyLocale::DecoderText::TuneStatus,v.bfo);GalaxyLocale::Font::drawFit(c,tuneStatus,160,162,304,&lgfx::fonts::Font2);
  if(!v.actions)return;
  if(v.presets){
    const uint8_t count=presetCount()+1;
    // Exactly nine ATS CW presets, plus CURRENT; avoid a large all-decoder stack array.
    char storage[10][64]{};const char* labels[10]{};
    for(uint8_t i=0;i<count&&i<10;++i){
      if(!i)snprintf(storage[i],sizeof(storage[i]),GalaxyLocale::DecoderText::CurrentFmt,static_cast<unsigned long>(v.frequency/1000),static_cast<unsigned long>(v.frequency%1000));
      else{const auto* p=presetAt(i-1);if(!p)continue;const char* name=p->label;if(!strncmp(name,"CW ",3))name+=3;
        snprintf(storage[i],sizeof(storage[i]),"%s  %lu.%03lu %s",name,static_cast<unsigned long>(p->frequencyKHz/1000),static_cast<unsigned long>(p->frequencyKHz%1000),p->modulation==RadioModulation::USB?"USB":p->modulation==RadioModulation::LSB?"LSB":"AM");}
      labels[i]=storage[i];
    }
    CwMenuUi::draw(c,GalaxyLocale::DecoderText::CwFreq,labels,nullptr,count>10?10:count,v.preset,GalaxyLocale::DecoderText::TurnSelect,GalaxyLocale::DecoderText::ClickTune,v.busy?GalaxyLocale::DecoderText::Tuning:v.preset==0?GalaxyLocale::DecoderText::Current:GalaxyLocale::DecoderText::Preset);
  }else{
    const char* labels[kActionCount]={GalaxyLocale::DecoderText::CwFreq,GalaxyLocale::DecoderText::Volume,GalaxyLocale::MenuText::Bandwidth,GalaxyLocale::DecoderText::ClearText,GalaxyLocale::DecoderText::Reset,GalaxyLocale::DecoderText::Spectrum,GalaxyLocale::DecoderText::Back,GalaxyLocale::DecoderText::ExitCw};
    char volume[12];snprintf(volume,sizeof(volume),"%u / 63",static_cast<unsigned>(v.volume));
    const char* values[kActionCount]={nullptr,volume,v.bandwidthSsb?CwBandwidth::label(v.bandwidth):"SSB",nullptr,nullptr,v.spectrum?GalaxyLocale::DecoderText::On:GalaxyLocale::DecoderText::Off,nullptr,nullptr};
    CwMenuUi::draw(c,GalaxyLocale::DecoderText::CwActions,labels,values,kActionCount,v.action,v.editing?(v.action==ActionBandwidth?GalaxyLocale::DecoderText::TurnChange:GalaxyLocale::DecoderText::TurnVolume):GalaxyLocale::DecoderText::TurnSelect,v.editing?GalaxyLocale::DecoderText::ClickDone:GalaxyLocale::DecoderText::ClickOpen,v.error&&v.error[0]?GalaxyLocale::DecoderText::error(v.error):nullptr,true);
  }
}
}
