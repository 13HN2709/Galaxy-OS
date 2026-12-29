#!/usr/bin/env python3
"""Exercise the actual shared frequency-page renderer with mocked LCD metrics.

The test extracts the production templates rather than duplicating their layout.
It uses every actual preset and the four actual locale catalogues; it is not an
LCD raster or exact LovyanGFX font-metrics test.
"""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/display/DisplayDriver.cpp").read_text(encoding="utf-8")

def section(start, end):
    assert src.count(start) == 1, start
    a = src.index(start)
    b = src.index(end, a)
    return src[a:b]

templates = (
    section("template <typename Canvas>\nint drawMenuDigitalText(",
            "template <typename Canvas>\nvoid drawQuickMenuOverlay(")
    + section("inline const char* localizedDecoderCategory(",
              "template <typename Canvas>\nvoid drawMenu(")
    + section("template <typename Canvas>\nvoid drawDecoderFrequencyPage(",
              "// ATS-compatible locator/country")
)

prefix = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <map>
#include <string>
#include "radio/DecoderFrequencyPresentation.h"
#include "locale/MenuText.h"
#include "locale/DecoderText.h"
#include "display/GermanMenuGlyph.h"

namespace lgfx {
struct IFont {int width,height;};
namespace fonts {
const IFont Font0{6,8}, Font2{10,16}, Font4{15,26};
}
}
enum Datum { TL_DATUM, MC_DATUM };
namespace GalaxyLocale::Font {
const lgfx::IFont Small{6,8}, Medium{10,16}, Large{15,26};
inline const lgfx::IFont* forMenu(const lgfx::IFont* normal,const char* text) {
#if GALAXY_LOCALE == GALAXY_LOCALE_DE || GALAXY_LOCALE == GALAXY_LOCALE_EN
    (void)text;
#else
    for(auto p=text; p&&*p; ++p)
        if(static_cast<unsigned char>(*p)>=128)
            return normal==&lgfx::fonts::Font0?&Small:normal==&lgfx::fonts::Font4?&Large:&Medium;
#endif
    return normal;
}
// Keep a datum-preserving mock of the former drawFit path, so that the
// regression can also exercise the old implementation.
template<class Canvas> void drawFit(Canvas& c,const char* text,int x,int y,int maxWidth,const lgfx::IFont* normal) {
    c.setFont(forMenu(normal,text));
    if(c.textWidth(text)>maxWidth)c.setFont(forMenu(&lgfx::fonts::Font0,text));
    c.drawString(text,x,y);
}
}
struct Bounds {int left=320,right=0,maxY=0;};
struct Canvas {
    Datum datum=TL_DATUM;
    const lgfx::IFont* font=&lgfx::fonts::Font0;
    std::map<int,Bounds> rows;
    void fillScreen(uint16_t){}
    void drawRect(int,int,int,int,uint16_t){}
    void drawFastHLine(int,int,int,uint16_t){}
    void setTextDatum(Datum d){datum=d;}
    void setFont(const lgfx::IFont* f){font=f;}
    void setTextColor(uint16_t){}
    void setTextColor(uint16_t,uint16_t){}
    int textWidth(const char* s) const {
        int n=0;
        for(auto p=reinterpret_cast<const unsigned char*>(s);*p;++p) {
            if((*p&0xc0)==0x80)continue;
            // Deliberately variable widths including wider W/M and narrow I.
            n+=*p==' '?font->width/2:*p=='I'||*p=='1'?font->width-2:*p=='W'||*p=='M'?font->width+2:font->width;
        }
        return n;
    }
    int drawString(const char* s,int x,int y) {
        const int width=textWidth(s);
        if(datum==MC_DATUM)x-=width/2;
        auto& row=rows[y];
        row.left=std::min(row.left,x);
        row.right=std::max(row.right,x+width);
        row.maxY=std::max(row.maxY,y+font->height);
        return width;
    }
    void fillCircle(int x,int y,int r,uint16_t){assert(x-r>=0&&x+r<320&&y-r>=0&&y+r<170);}
    void drawPixel(int x,int y,uint16_t){assert(x>=0&&x<320&&y>=0&&y<170);}
};
'''

suffix = r'''
static void centered(const Canvas& c,int y) {
    const auto it=c.rows.find(y);
    assert(it!=c.rows.end());
    const auto& row=it->second;
    if(row.left<18||row.right>302||std::abs(row.left+row.right-320)>2||row.maxY>149)
        std::fprintf(stderr,"row y=%d x=%d..%d bottom=%d\n",y,row.left,row.right,row.maxY);
    assert(row.left>=18&&row.right<=302);
    assert(std::abs(row.left+row.right-320)<=2);
    assert(row.maxY<=149);
}
int main() {
    unsigned pages=0, presets=0, bfo=0;
    for(uint8_t cat=0;cat<kDecoderFrequencyCategoryCount;++cat) {
        const auto& group=kDecoderFrequencyCategories[cat];
        for(uint8_t s=0;s<=group.presetCount;++s) {
            Canvas c;
            c.datum=(s%2)?MC_DATUM:TL_DATUM; // previous screen state must not matter
            drawDecoderFrequencyPage(c,cat,s);
            centered(c,10);centered(c,137);
            if(s==0){centered(c,72);centered(c,101);}
            else {
                ++presets;centered(c,43);centered(c,88);centered(c,113);
                if(kDecoderFrequencyPresets[group.firstPreset+s-1].bfoOffsetHz!=0){centered(c,126);++bfo;}
                else assert(c.rows.count(126)==0);
            }
            const auto& footer=c.rows.at(151);
            assert(footer.left>=12&&footer.right<=308&&footer.maxY<=170);
            assert(c.datum==TL_DATUM&&c.font==&lgfx::fonts::Font0);
            ++pages;
        }
    }
    assert(presets==kDecoderFrequencyPresetCount);
    assert(pages==presets+kDecoderFrequencyCategoryCount&&bfo>0);
    std::printf("Decoder frequency page: locale %d, %u pages, %u presets, %u BFO rows centered\n",
                GALAXY_LOCALE,pages,presets,bfo);
}
'''
with tempfile.TemporaryDirectory() as td:
    path = Path(td)
    test = path / "test.cpp"
    test.write_text(prefix + "\n" + templates + "\n" + suffix, encoding="utf-8")
    for lang in range(4):
        exe=path / f"freq-page-{lang}"
        flags = ["-O2", "-Wall", "-Wextra", "-pedantic"]
        if os.environ.get("SANITIZE") == "1":
            flags = ["-O1", "-g", "-Wall", "-Wextra", "-pedantic",
                     "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
        subprocess.run(["g++", "-std=c++17", *flags, f"-DGALAXY_LOCALE={lang}",
                        "-I", str(root / "src"), "-I", str(root / "tests/performance_stubs"),
                        str(test), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
