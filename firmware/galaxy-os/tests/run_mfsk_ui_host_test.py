#!/usr/bin/env python3
"""Render the actual MFSK UI template against bounded mock LCD coordinates."""
from pathlib import Path
import tempfile
import subprocess
root=Path(__file__).resolve().parents[1]
src=(root/"src/digital/mfsk/MfskUi.h").read_text()
assert src.count("namespace MfskUi {")==1
prefix=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "digital/mfsk/MfskSession.h"
#include "display/DecoderTextLayout.h"
#include "locale/DecoderText.h"
namespace lgfx {
struct IFont{int height;};
namespace fonts { const IFont FreeSansBold9pt7b{22},Font2{16}; }
}
enum Datum{TL_DATUM,MC_DATUM};
namespace GalaxyLocale::Font{
template<class Canvas> void drawFit(Canvas& c,const char* s,int x,int y,int width,const lgfx::IFont* f){
 c.setFont(f);std::string t=s;while(!t.empty()&&c.textWidth(t.c_str())>width)t.pop_back();c.drawString(t.c_str(),x,y);
}
}
struct Canvas{
 struct Line{std::string text;int y;uint16_t color;};
 std::vector<Line> lines;
 const lgfx::IFont* font=&lgfx::fonts::Font2;
 Datum datum=TL_DATUM;uint16_t color=0;
 void fillScreen(uint16_t){lines.clear();}
 void setFont(const lgfx::IFont* f){font=f;}
 void setTextDatum(Datum d){datum=d;}
 void setTextColor(uint16_t c){color=c;}
 int textWidth(const char* s){int w=0;for(;*s;++s)w+=*s=='W'?17:*s=='I'?6:*s==' '?5:9;return w;}
 void drawFastHLine(int x,int y,int w,uint16_t){assert(x>=0&&x+w<=320&&y>=0&&y<170);}
 int drawString(const char* s,int x,int y){
   int w=textWidth(s);int h=font->height;
   if(datum==MC_DATUM){x-=w/2;y-=h/2;}
   assert(x>=0&&x+w<=320&&y>=0&&y+h<=170);
   if(color==0x07E0){assert(datum==TL_DATUM&&x==14&&x+w<=306&&y>=61&&y+h<=139);}
   lines.push_back({s,y,color});return w;
 }
 size_t rows(){return std::count_if(lines.begin(),lines.end(),[](auto& l){return l.color==0x07E0;});}
 bool hasPrefix(const char* p){return std::any_of(lines.begin(),lines.end(),[&](auto& l){return l.text.rfind(p,0)==0;});}
};
'''
suffix=r'''
int main(){
 using namespace mfsk;
 unsigned checked=0;
 for(auto mode:{Mode::Mfsk16,Mode::Mfsk32}){
   SessionView v;v.mode=mode;v.frequency=15000;v.bfo=-150;Canvas c;
   for(auto stage:{Stage::Starting,Stage::Closing,Stage::Error}){
      v.stage=stage;
      for(auto failure:{Failure::None,Failure::TuneUsb,Failure::Busy,Failure::Device,Failure::Restore}){
        v.failure=failure;v.deviceError=-32;MfskUi::draw(c,v);assert(!c.rows());++checked;
      }
   }
   v.stage=Stage::Receiving;
   for(auto state:{TextState::CenterSearch,TextState::Quality,TextState::Receiving,TextState::PicturePaused})
   for(bool fresh:{true,false})
   for(bool populated:{true,false}){
     v.fresh=fresh;v.rx.state=state;v.rx.centerHz=1500;
     if(populated){std::memset(v.rx.text,'W',384);v.rx.text[384]=0;}else v.rx.text[0]=0;
     MfskUi::draw(c,v);
     assert(c.rows()==(populated?3u:0u));
     assert(c.hasPrefix("RX  ")==(fresh&&state==TextState::Receiving));
     assert(c.hasPrefix("PIC / TEXT PAUSE")==(fresh&&state==TextState::PicturePaused));
     ++checked;
   }
 }
 std::printf("MFSK UI: %u bounded renderer states; no stale lock, three rows\n",checked);
}
'''
with tempfile.TemporaryDirectory() as td:
    path=Path(td)
    code=path/"mfsk_ui.cpp"
    code.write_text(prefix+"\n"+src[src.index("namespace MfskUi {"):]+"\n"+suffix)
    for locale in range(4):
        exe=path/f"mfsk-ui-{locale}"
        subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra","-Werror","-pedantic",
                        f"-DGALAXY_LOCALE={locale}","-I",str(root/"src"),str(code),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
