#pragma once
#include "MfskSession.h"
#include <cstdio>
#include "../../locale/LocaleFont.h"
#include "../../locale/DecoderText.h"
#include "../../display/DecoderTextLayout.h"
namespace MfskUi {
template<class Canvas> void draw(Canvas& c,const mfsk::SessionView& v){
    using namespace GalaxyLocale::DecoderText;
    using mfsk::Stage;using mfsk::Failure;
    const char* mode=v.mode==mfsk::Mode::Mfsk32?"MFSK32":"MFSK16";
    auto line=[&](const char* s,int y,uint16_t color){
        c.setTextColor(color);c.setTextDatum(MC_DATUM);
        GalaxyLocale::Font::drawFit(c,s,160,y,300,&lgfx::fonts::Font2);
    };
    c.fillScreen(0);
    char title[80];
    if(v.stage!=Stage::Receiving){
        snprintf(title,sizeof(title),v.stage==Stage::Starting?PskStarting:v.stage==Stage::Closing?PskStopping:PskError,mode);
        line(title,32,0x07FF);
        const char* detail=v.stage==Stage::Starting?WaitAudioWifi:v.stage==Stage::Closing?RestoreReceiver:
            v.failure==Failure::TuneUsb?PskTuneUsb:v.failure==Failure::Restore?ErrAudioRestore:ErrAudioWifi;
        line(detail,76,0xFFFF);
        if(v.deviceError){char err[32];snprintf(err,sizeof(err),"ADC / RX: %d",v.deviceError);line(err,103,0xFFFF);}
        line(LongExit,150,0x07FF);return;
    }
    snprintf(title,sizeof(title),"%s | %.3f kHz | USB",mode,v.frequency+v.bfo/1000.0);
    line(title,15,0x07FF);
    // Receiving is protocol-quality qualified, not a received-message or
    // calibrated S-meter claim. Stale data never displays a live lock.
    if(v.fresh&&v.rx.state==mfsk::TextState::Receiving)
        snprintf(title,sizeof(title),"RX  %.1f Hz",static_cast<double>(v.rx.centerHz));
    else if(v.fresh&&v.rx.state==mfsk::TextState::PicturePaused)
        snprintf(title,sizeof(title),"PIC / TEXT PAUSE");
    else snprintf(title,sizeof(title),"%s",v.fresh?Search:Wait);
    line(title,35,0x07FF);
    c.drawFastHLine(8,46,304,0x001F);
    c.setFont(&lgfx::fonts::FreeSansBold9pt7b);c.setTextDatum(TL_DATUM);c.setTextColor(0x07E0);
    const auto rows=DecoderTextLayout::wrapWords(v.rx.text,[&](const char* s){return c.textWidth(s);});
    for(size_t row=0;row<rows.count;++row)
        c.drawString(rows.text[row],DecoderTextLayout::kLeft,DecoderTextLayout::kTop+static_cast<int>(row)*DecoderTextLayout::kRowStep);
    if(!rows.count){snprintf(title,sizeof(title),WaitPsk,mode);line(title,83,0xFFFF);}
    line(LongExit,157,0x07FF);
}
}
