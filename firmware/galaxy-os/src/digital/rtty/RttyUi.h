#pragma once
#include "RttySession.h"
#include "RttyTextLayout.h"
// Reuse the already imported ATS decoder-page geometry and menu renderer,
// read-only; CW and FTX implementations are not modified.
#include "../../cw/CwPageLayout.h"
#include "../../cw/CwMenuUi.h"
#include "../../locale/DecoderText.h"
namespace RttyUi {
template<class Canvas> void drawHeader(Canvas& c,const RttySession::View& v){
  constexpr uint16_t bg=0x0000,cyan=0x07FF;
  char frequency[24],counter[16],mode[32],detail[64];
  snprintf(frequency,sizeof(frequency),"%lu.%03lu",static_cast<unsigned long>(v.frequency/1000),static_cast<unsigned long>(v.frequency%1000));
  c.setTextColor(0xFFFF,bg);c.setTextDatum(TL_DATUM);
  const int fw=c.drawString(frequency,8,5,&lgfx::fonts::Orbitron_Light_24);
  c.setFont(&lgfx::fonts::Font0);c.setTextColor(cyan,bg);
  const int unitX=8+fw+4;const int unitW=c.textWidth("MHz");c.drawString("MHz",unitX,15);
  const int left=unitX+unitW+5;
  snprintf(counter,sizeof(counter),"TXT %03u",static_cast<unsigned>(v.text?strlen(v.text):0));
  c.setFont(&lgfx::fonts::Font2);if(311-c.textWidth(counter)-left<65)c.setFont(&lgfx::fonts::Font0);
  const int counterLeft=311-c.textWidth(counter);
  c.setTextDatum(TR_DATUM);c.drawString(counter,311,1);
  const auto reception=RttyQuality::reception(v.qualityFresh,v.signal,v.framingReady);
  if(left+12<counterLeft)c.fillRect(left,3,9,9,RttyQuality::color(reception));
  if(v.autoEnabled&&v.autoSearching){
    if(v.autoPaused)snprintf(mode,sizeof(mode),"AUTO PAUSE");
    else if(v.qualityFresh)snprintf(mode,sizeof(mode),"AUTO %u/4 Q%u",unsigned(v.autoPair+1),unsigned(v.quality));
    else snprintf(mode,sizeof(mode),"AUTO %u/4 Q--",unsigned(v.autoPair+1));
  }else if(v.autoEnabled){
    if(v.qualityFresh)snprintf(mode,sizeof(mode),"A %.2f Q%u",v.baud,unsigned(v.quality));
    else snprintf(mode,sizeof(mode),"A %.2f Q--",v.baud);
  }else if(v.qualityFresh)snprintf(mode,sizeof(mode),"%.2f Bd Q%u",v.baud,static_cast<unsigned>(v.quality));
  else snprintf(mode,sizeof(mode),"%.2f Bd Q--",v.baud);
  c.setTextDatum(TL_DATUM);if(counterLeft>left+16)GalaxyLocale::Font::drawFit(c,mode,left+13,1,counterLeft-left-15,&lgfx::fonts::Font2);
  if(v.autoEnabled&&v.autoSearching){
    if(v.autoPaused)snprintf(detail,sizeof(detail),"AUTO (TEST) / PAUSE");
    else snprintf(detail,sizeof(detail),"%u/2 %.2f Bd %uHz %u%%",unsigned(v.autoPass),v.baud,unsigned(v.shift),unsigned(v.autoProgress));
  }else if(v.qualityFresh&&v.signal&&v.mark>0&&v.space>0)snprintf(detail,sizeof(detail),"M%.0f S%.0f %s",v.mark,v.space,v.polarity?"REV":"NOR");
  else snprintf(detail,sizeof(detail),"M-- S-- %s",v.polarity?"REV":"NOR");
  if(left<311)GalaxyLocale::Font::drawFit(c,detail,left,17,311-left,&lgfx::fonts::Font2);
}
template<class Canvas> void drawQualityMeter(Canvas& c,const RttySession::View& v){
  c.fillRect(8,34,304,12,0);c.drawRect(8,34,304,12,0x001F);
  c.fillRect(9,35,302,10,0x2104);
  const unsigned q=v.qualityFresh?v.quality:0;
  const int width=static_cast<int>(302u*(q>100?100:q)/100u);
  if(width)c.fillRect(9,35,width,10,0x07FF);
}
template<class Canvas> void draw(Canvas& c,const RttySession::View& v){
  using namespace RttySession;
  if(v.stage!=Stage::Active){
    c.fillScreen(0);c.drawRect(8,8,304,154,0x001F);
    c.setTextDatum(MC_DATUM);c.setTextColor(0x07FF);c.setFont(&lgfx::fonts::Font2);
    GalaxyLocale::Font::drawFit(c,v.stage==Stage::Starting?GalaxyLocale::DecoderText::RttyStarting:v.stage==Stage::Closing?GalaxyLocale::DecoderText::RttyStopping:GalaxyLocale::DecoderText::RttyError,160,43,288,&lgfx::fonts::Font2);
    c.setTextColor(0xFFFF);GalaxyLocale::Font::drawFit(c,v.stage==Stage::Error?GalaxyLocale::DecoderText::error(v.error):v.stage==Stage::Starting?GalaxyLocale::DecoderText::WaitAudioWifi:GalaxyLocale::DecoderText::RestoreReceiver,160,78,288,&lgfx::fonts::Font2);
    c.setTextColor(0x07FF);GalaxyLocale::Font::drawFit(c,v.stage==Stage::Error?GalaxyLocale::DecoderText::RetryClose:GalaxyLocale::DecoderText::LongExit,160,144,288,&lgfx::fonts::Font2);return;
  }
  CwPageLayout::draw(c,v.frequency,"",v.text,GalaxyLocale::DecoderText::WaitRtty,0,100,v.spectrum?v.bins:nullptr,false,false,false);
  drawHeader(c,v);if(!v.spectrum)drawQualityMeter(c,v);
  c.setFont(&lgfx::fonts::FreeSansBold9pt7b);
  c.setTextDatum(TL_DATUM);
  c.setTextColor(0x07E0);
  const auto lines=RttyTextLayout::wrap(v.text,[&](const char* row){return c.textWidth(row);});
  for(size_t row=0;row<lines.count;++row) {
    if(lines.text[row][0]) c.drawString(lines.text[row],RttyTextLayout::kLeft,RttyTextLayout::kTop+static_cast<int>(row)*RttyTextLayout::kRowStep);
  }
  if(!v.text||!v.text[0]){
    c.setTextDatum(ML_DATUM);c.setTextColor(0x07FF);
    GalaxyLocale::Font::drawFit(c,v.autoEnabled&&v.autoSearching?GalaxyLocale::DecoderText::RttyAutoSearching:GalaxyLocale::DecoderText::WaitRtty,14,65,292,&lgfx::fonts::FreeSansBold9pt7b);
  }
  c.setTextDatum(MC_DATUM);c.setTextColor(0x07FF);c.setFont(&lgfx::fonts::Font2);
  GalaxyLocale::Font::drawFit(c,v.bfoAuto?GalaxyLocale::DecoderText::ActionsExit:GalaxyLocale::DecoderText::BfoActionsExit,160,162,304,&lgfx::fonts::Font2);
  if(!v.actions)return;
  if(v.presets){
    // Ten ATS RTTY presets plus explicit BACK, retaining the requested
    // accessible cancellation path without exiting the whole decoder.
    const uint8_t n=presetCount(),count=n+1;
    char storage[11][40]{};const char* labels[11]{};
    for(uint8_t i=0;i<n&&i<10;++i){
      const auto* p=presetAt(i);if(!p)continue;
      const char* name=p->label;if(!strncmp(name,"RTTY ",5))name+=5;else if(!strncmp(name,"PINNEBERG ",10))name+=10;
      snprintf(storage[i],sizeof(storage[i]),"%s  %u.%03u %s",name,static_cast<unsigned>(p->frequencyKHz/1000),static_cast<unsigned>(p->frequencyKHz%1000),p->modulation==RadioModulation::USB?"USB":p->modulation==RadioModulation::LSB?"LSB":"AM");
      labels[i]=storage[i];
    }
    if(n<=10)labels[n]=GalaxyLocale::DecoderText::Back;
    CwMenuUi::draw(c,GalaxyLocale::DecoderText::RttyFreq,labels,nullptr,count>11?11:count,v.preset,GalaxyLocale::DecoderText::TurnSelect,GalaxyLocale::DecoderText::ClickApply,v.busy?GalaxyLocale::DecoderText::Tuning:v.preset==n?GalaxyLocale::DecoderText::Back:GalaxyLocale::DecoderText::Ready);
  }else{
    const char* labels[kActionCount]={GalaxyLocale::DecoderText::RttyFreq,GalaxyLocale::DecoderText::BfoMode,GalaxyLocale::DecoderText::RttyProfile,GalaxyLocale::DecoderText::BaudRate,GalaxyLocale::DecoderText::Polarity,GalaxyLocale::DecoderText::Volume,GalaxyLocale::DecoderText::ClearText,GalaxyLocale::DecoderText::Reset,GalaxyLocale::DecoderText::Spectrum,GalaxyLocale::DecoderText::Back,GalaxyLocale::DecoderText::ExitRtty};
    char baud[24],volume[16],tone[64];
    if(v.autoEnabled&&v.autoSearching)snprintf(baud,sizeof(baud),"-- / --");
    else snprintf(baud,sizeof(baud),"%.2f / %u",v.baud,unsigned(v.shift));
    snprintf(volume,sizeof(volume),"%u / 63",static_cast<unsigned>(v.volume));
    if(v.autoEnabled&&v.autoSearching)snprintf(tone,sizeof(tone),"%s %u/4",GalaxyLocale::DecoderText::RttyAutoSearching,unsigned(v.autoPair+1));
    else if(v.mark>0&&v.space>0)snprintf(tone,sizeof(tone),"M %.0f S %.0f Hz",v.mark,v.space);else snprintf(tone,sizeof(tone),"%s",GalaxyLocale::DecoderText::ToneSearch);
    const char* values[kActionCount]={nullptr,v.bfoAuto?"AUTO":GalaxyLocale::DecoderText::Manual,v.autoEnabled?"AUTO (TEST)":GalaxyLocale::DecoderText::Manual,baud,v.autoEnabled&&v.autoSearching?"--":v.polarity?GalaxyLocale::DecoderText::Reverse:"NORMAL",volume,nullptr,nullptr,v.spectrum?GalaxyLocale::DecoderText::On:GalaxyLocale::DecoderText::Off,nullptr,nullptr};
    CwMenuUi::draw(c,GalaxyLocale::DecoderText::RttyActions,labels,values,kActionCount,v.action,v.editing?GalaxyLocale::DecoderText::TurnChange:GalaxyLocale::DecoderText::TurnSelect,v.editing?GalaxyLocale::DecoderText::ClickDone:GalaxyLocale::DecoderText::ClickOpen,v.error&&v.error[0]?GalaxyLocale::DecoderText::error(v.error):tone,true);
  }
}
}
