// Original Galaxy OS presentation, inspired by FoxClover's visual hierarchy.
// All values are read-only; no new tuning, network, audio or decoder services.
void drawRockyDxChip(RockyDxModel::Rect r,const char* text,bool accent=false){
  spr.fillRoundRect(r.x,r.y,r.w,r.h,6,TH.box_bg);
  spr.drawRoundRect(r.x,r.y,r.w,r.h,6,accent?TH.mode_border:TH.box_border);
  spr.setClipRect(r.x+2,r.y+1,r.w-4,r.h-2);
  spr.setTextDatum(MC_DATUM);spr.setTextColor(accent?TH.mode_text:TH.box_text);
  GalaxyLocale::Font::drawFit(spr,text,r.x+r.w/2,r.y+r.h/2,r.w-6,FONT_SMALL);
  spr.clearClipRect();
}

void drawRockyDxMeter(const char* label,int value,int full,const char* unit,RockyDxModel::Rect r,uint16_t color){
  spr.setFont(FONT_SMALL);spr.setTextDatum(ML_DATUM);spr.setTextColor(TH.text_muted);
  spr.setClipRect(4,r.y-4,47,r.h+7);
  spr.drawString(label,6,r.y+r.h/2);spr.clearClipRect();
  spr.fillRoundRect(r.x,r.y,r.w,r.h,3,TH.smeter_bar_empty);
  const int w=RockyDxModel::bar(value,full,r.w);
  if(w>0) spr.fillRect(r.x,r.y,w,r.h,color);
  char text[24];
  if(value<0)snprintf(text,sizeof(text),"-- %s",unit);
  else snprintf(text,sizeof(text),"%d %s",value,unit);
  spr.setTextDatum(MR_DATUM);spr.setTextColor(TH.text);
  spr.setClipRect(245,r.y-4,69,r.h+8);
  GalaxyLocale::Font::drawFit(spr,text,314,r.y+r.h/2,69,FONT_SMALL);
  spr.clearClipRect();
}

void drawLayoutRockyDx(){
  using namespace RockyDxModel;
  const bool fm=currentMode==FM,ssb=isSSB();
  uint8_t hour=0,minute=0;
  char utc[16];
  if(clockGetHM(&hour,&minute))snprintf(utc,sizeof(utc),"%02u:%02u UTC",unsigned(hour),unsigned(minute));
  else snprintf(utc,sizeof(utc),"--:-- UTC");

  spr.setFont(FONT_SMALL);spr.setTextDatum(ML_DATUM);spr.setTextColor(TH.text_muted);
  spr.drawString(utc,6,8);
  spr.setTextDatum(MC_DATUM);
  GalaxyLocale::Font::drawFit(spr,snapshot.bandName,160,8,105,FONT_SMALL);
  drawSaveIndicator(212,0);drawWiFiIndicator(264,0);
  // Same battery reading as the other normal layouts. Do not display
  // the existing synthetic theme-preview battery states here.
  if(!ui.themePreview)drawBattery(285,0,false);
  spr.drawFastHLine(4,17,312,TH.scale_line);

  char bw[32],step[32],vol[24];
  snprintf(bw,sizeof(bw),"BW %s",ui.bandwidthLabel?ui.bandwidthLabel:"--");
  const uint8_t cursor=getFreqInputPos();
  const bool cursorOn=currentCmd==CMD_FREQ&&cursor<17;
  if(cursorOn)snprintf(step,sizeof(step),"%lu %s",(unsigned long)MiniOsMenu::frequencyLineStep(cursor,currentMode==AM),ssb?"Hz":"kHz");
  else snprintf(step,sizeof(step),"%s",ui.stepLabel?ui.stepLabel:"--");
  snprintf(vol,sizeof(vol),"%s %u",ui.muted?"M":"VOL",unsigned(volume));
  const char* status=fm?(radioReady&&snapshot.rssi>=0?(snapshot.stereo&&fmStereoIdx!=FM_STEREO_MONO?"STEREO":"MONO"):"--"):(!radioReady?"--":ui.attenuation?"ATT":ui.agcAuto?"AGC A":"AGC M");
  drawRockyDxChip(kChips[0],bandModeDesc[currentMode],true);
  drawRockyDxChip(kChips[1],status);
  drawRockyDxChip(kChips[2],bw);
  drawRockyDxChip(kChips[3],step,cursorOn);
  drawRockyDxChip(kChips[4],vol,ui.muted);

  char freq[24];frequency(freq,sizeof(freq),snapshot.frequencyKHz,snapshot.bfoOffsetHz,fm,ssb,radioReady);
  spr.setTextSize(1.f);spr.setFont(FONT_LARGE);
  const float sz=scale(spr.textWidth(freq),spr.fontHeight(),kFrequency.w-4,kFrequency.h-3);
  spr.setClipRect(kFrequency.x,kFrequency.y,kFrequency.w,kFrequency.h);
  spr.setTextDatum(ML_DATUM);spr.setTextColor(TH.freq_text);spr.setTextSize(sz);
  spr.drawString(freq,kFrequency.x+2,kFrequency.y+kFrequency.h/2);
  spr.setTextSize(1.f);spr.clearClipRect();
  if(cursorOn) spr.drawFastHLine(kFrequency.x,kFrequency.y+kFrequency.h-1,kFrequency.w,TH.freq_hl_sel);
  spr.setFont(FONT_LARGE);spr.setTextDatum(MC_DATUM);spr.setTextColor(TH.funit_text);
  spr.drawString(fm?"MHz":"kHz",kUnit.x+kUnit.w/2,kUnit.y+kUnit.h/2);

  char station[112]={}, meta[65]={};
  const char* name=getStationName();
  if(!radioReady)snprintf(station,sizeof(station),"%s",GalaxyLocale::ProgramText::LayoutNoRx);
  else if(fm&&snapshot.rdsAvailable){
    RdsViewOptions::text(ui.rdsMode,snapshot.piCode,snapshot.pty,true,
      snapshot.radioText,millis(),meta,sizeof(meta));
    const bool hasName=name&&*name;
    if(hasName)snprintf(station,sizeof(station),"RDS %s",name);
    else if(meta[0]){snprintf(station,sizeof(station),"RDS %s",meta);meta[0]=0;}
  }else if(!fm&&name&&static_cast<uint8_t>(*name)==0xFF&&name[1]){
    // EiBi is a schedule match, not independent reception identification.
    snprintf(station,sizeof(station),"EiBi: %s",name+1);
  }
  if(!station[0])snprintf(station,sizeof(station),"%s",snapshot.bandName);
  for(char* q=station;*q;++q)if(*q=='\n'||*q=='\r'||*q=='\t')*q=' ';
  spr.setClipRect(kStation.x,kStation.y,kStation.w,kStation.h);
  spr.setTextDatum(ML_DATUM);spr.setTextColor(TH.rds_text);
  GalaxyLocale::Font::drawFit(spr,station,kStation.x,kStation.y+kStation.h/2,kStation.w,FONT_SMALL);
  spr.clearClipRect();

  drawRockyDxMeter("RSSI",radioReady?snapshot.rssi:-1,100,"dBuV",kRssi,TH.smeter_bar);
  drawRockyDxMeter("SNR",radioReady?snapshot.snr:-1,50,"dB",kSnr,TH.smeter_bar_plus);
  spr.drawFastHLine(4,136,312,TH.scale_line);
  char lo[24],hi[24];
  frequency(lo,sizeof(lo),snapshot.bandMinimumKHz,0,fm,false,radioReady);
  frequency(hi,sizeof(hi),snapshot.bandMaximumKHz,0,fm,false,radioReady);
  spr.setTextDatum(TL_DATUM);spr.setTextColor(TH.scale_text);spr.setFont(FONT_SMALL);
  spr.drawString(lo,kRulerLeft,138);
  spr.setTextDatum(TR_DATUM);spr.drawString(hi,kRulerRight,138);
  spr.drawFastHLine(kRulerLeft,kRulerY,kRulerRight-kRulerLeft+1,TH.scale_line);
  for(int n=0;n<=40;++n){
    const int x=kRulerLeft+(kRulerRight-kRulerLeft)*n/40;
    const int h=n%10==0?7:n%5==0?5:3;
    spr.drawFastVLine(x,kRulerY-h+1,h,TH.scale_line);
  }
  const int pos=radioReady?marker(snapshot.frequencyKHz,snapshot.bandMinimumKHz,snapshot.bandMaximumKHz):-1;
  if(pos>=0) spr.fillRect(pos>kRulerLeft?pos-1:pos,kRulerY-8,pos==kRulerLeft||pos==kRulerRight?2:3,11,TH.scale_pointer);
  spr.setFont(FONT_DEFAULT);spr.setTextDatum(MC_DATUM);spr.setTextColor(TH.text_muted);
  spr.setClipRect(4,160,312,10);
  for(char* q=meta;*q;++q)if(*q=='\n'||*q=='\r'||*q=='\t')*q=' ';
  GalaxyLocale::Font::drawFit(spr,meta[0]?meta:"Rocky DX",160,165,310,FONT_DEFAULT);
  spr.clearClipRect();
}
