#!/usr/bin/env python3
"""Exercise the actual shared decoder-page template with a mock LCD."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
src=(root/"src/cw/CwPageLayout.h").read_text(encoding="utf-8")
start="namespace CwPageLayout {"
assert src.count(start)==1
page=src[src.index(start):]
prefix=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cstdint>
#include "display/DecoderTextLayout.h"
#include "locale/DecoderText.h"
namespace lgfx {
struct IFont {int height;};
namespace fonts { const IFont FreeSansBold9pt7b{22}, Font2{16}, Orbitron_Light_24{24}; }
}
enum Datum {TL_DATUM,TR_DATUM,ML_DATUM,MC_DATUM};
namespace GalaxyLocale::Font {
template<class Canvas> void drawFit(Canvas& c,const char* text,int x,int y,int width,const lgfx::IFont* f){
  c.setFont(f);
  std::string fitted=text?text:"";
  while(c.textWidth(fitted.c_str())>width&&!fitted.empty())fitted.pop_back();
  c.drawString(fitted.c_str(),x,y);
}
}
struct Line {std::string text;int x,y,w,h;Datum datum;};
struct Canvas {
  const lgfx::IFont* font=&lgfx::fonts::Font2;
  Datum datum=TL_DATUM;uint16_t color=0;
  std::vector<Line> lines;
  int fills=0,segments=0,spectrumLines=0;
  bool meter=false;
  void fillScreen(uint16_t){++fills;}
  void drawRect(int x,int y,int w,int h,uint16_t){if(x==8&&y==34&&w==304&&h==12)meter=true;}
  void fillRect(int,int y,int,int,uint16_t){if(y==36)++segments;}
  void drawFastHLine(int,int,int,uint16_t){}
  void drawLine(int,int,int,int,uint16_t){++spectrumLines;}
  void setFont(const lgfx::IFont* f){font=f;}
  void setTextDatum(Datum d){datum=d;}
  void setTextColor(uint16_t c){color=c;}
  int textWidth(const char* text)const{
    int w=0;
    for(;*text;++text)w+=*text=='W'?17:*text=='I'?6:*text==' '?5:13;
    return w;
  }
  int drawString(const char* s,int x,int y){
    const int w=textWidth(s);
    if(color==0x07E0&&y>=46)lines.push_back({s,x,y,w,font->height,datum});
    return w;
  }
  int drawString(const char* s,int x,int y,const lgfx::IFont* f){setFont(f);return drawString(s,x,y);}
};
'''
suffix=r'''
static void check(const char* text,bool header,bool spectrum,bool wrapWords,bool drawDecoded){
  Canvas c;uint8_t bins[32];std::fill_n(bins,32,5);
  CwPageLayout::draw(c,7030,"TEST",text,"WAIT",500,500,spectrum?bins:nullptr,wrapWords,header,drawDecoded);
  assert(c.fills==1&&c.meter);
  assert(spectrum?c.spectrumLines>0:c.segments==37);
  if(!drawDecoded){assert(c.lines.empty());return;}
  assert(c.lines.size()<=3);
  assert(c.lines.empty()==(!text||!*text));
  int previous=-1;
  for(const auto& l:c.lines){
    assert(l.datum==TL_DATUM&&l.x==14&&l.x+l.w<=306);
    assert(l.y>=61&&l.y<=117&&(l.y-61)%28==0&&l.y>previous);
    assert(l.y+l.h<=139);
    previous=l.y;
  }
}
int main(){
  // CW and PSK have the default header, NAVTEX and Olivia their own headers;
  // RTTY keeps its own body and calls the shared frame with drawDecoded=false.
  for(bool header:{false,true})for(bool spectrum:{false,true}){
    check("CQ DE TEST 73",header,spectrum,true,true);
    check(std::string(512,'W').c_str(),header,spectrum,true,true);
    check("A\nB\nC\nD",header,spectrum,true,true);
    check("",header,spectrum,true,true);
    check(nullptr,header,spectrum,true,true);
    check(std::string(512,'W').c_str(),header,spectrum,false,false);
  }
  std::printf("Shared decoder page: 24 renderer cases, three body rows, header/meter and RTTY bypass verified\n");
}
'''
with tempfile.TemporaryDirectory() as td:
    path=Path(td)
    code=path/"page.cpp"
    code.write_text(prefix+"\n"+page+"\n"+suffix,encoding="utf-8")
    exe=path/"decoder-page"
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra","-Werror","-pedantic",
                    "-I",str(root/"src"),str(code),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
