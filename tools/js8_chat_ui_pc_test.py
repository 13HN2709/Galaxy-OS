#!/usr/bin/env python3
"""Exercise the actual JS8 UI header against a synthetic host Canvas.

No firmware build, radio I/O, audio, decoder, or device access. Stub the
session status boundary and graphic metrics only. Not a real LCD/font proof.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = Path("firmware/galaxy-os/src")
HEADERS = (
    "digital/js8/Js8Ui.h", "digital/js8/Js8ChatPresentation.h", "digital/js8/Js8ReceptionDiagnostics.h",
    "digital/js8/Js8Mode.h", "digital/js8/Js8Presets.h",
    "locale/LocaleFont.h", "locale/LocaleConfig.h",
    "locale/DecoderText.h", "locale/DecoderText_de.h", "locale/DecoderText_en.h",
    "locale/DecoderText_it.h", "locale/DecoderText_ru.h",
)

MOCKS = {
  "LovyanGFX.hpp": "#pragma once\n#include <cstdint>\nnamespace lgfx {\nstruct IFont { const char* name; int width,height; };\nnamespace fonts {\ninline constexpr IFont Font0{\"small\",6,8}, Font2{\"medium\",8,16}, Font4{\"large\",12,24}, Orbitron_Light_24{\"frequency\",14,24};\n}\n}\nenum Datum { TL_DATUM, TR_DATUM, MC_DATUM, BC_DATUM };\n",
  "locale/LocaleFontDataLatin.h": "#pragma once\nnamespace GalaxyLocale::FontData {\ninline constexpr lgfx::IFont Small{\"unicode-small\",6,8}, Medium{\"unicode-medium\",9,16}, Large{\"unicode-large\",12,24};\n}\n",
  "locale/LocaleFontDataRussian.h": "#pragma once\nnamespace GalaxyLocale::FontData {\ninline constexpr lgfx::IFont Small{\"unicode-small\",6,8}, Medium{\"unicode-medium\",9,16}, Large{\"unicode-large\",12,24};\n}\n",
  "cw/CwMenuUi.h": "#pragma once\n#include <LovyanGFX.hpp>\n#include \"../locale/LocaleFont.h\"\n#include <algorithm>\n#include <cstdio>\nnamespace CwMenuUi {\ninline constexpr uint16_t kWhite=0xffff,kBlue=0x001f,kCyan=0x07ff,kMuted=0x7bef;\ntemplate <class... Args> void draw(Args&&...) {}\n}\n",
  "digital/js8/Js8Session.h": "#pragma once\n// Host substitute for the status/view boundary; no receiver, audio or state machine.\n#include \"Js8ChatPresentation.h\"\n#include \"Js8Mode.h\"\n#include \"Js8Presets.h\"\nnamespace Js8DictionaryStorage { enum class State { Missing,Ready,LowSpace,Invalid,Unavailable,Failed,Cancelled }; }\nstruct Js8RxService {\n static constexpr size_t kHistory=6;\n struct Line { char text[256]{};uint32_t sequence=0;uint16_t offsetHz=0;uint8_t flags=0;Js8Mode::Mode mode=Js8Mode::Mode::Normal; };\n struct Status {\n bool prepared=false,receiving=false,decoding=false,utc=false,offlineLocked=false;\n Js8DictionaryStorage::State dictionary=Js8DictionaryStorage::State::Missing;\n uint32_t windows=0,frames=0,dropped=0,decodeMs=0;uint16_t fillPercent=0,lastCandidates=0,lastVerified=0;bool lastResult=false;uint8_t count=0;Line lines[kHistory]{};\n };\n};\nnamespace Js8Session {\nconstexpr uint8_t kActions=8;\nenum class Stage:uint8_t{Idle,Waiting,Preparing,Suspending,Tuning,Active,Restarting,Closing,Restoring,Error};\nstruct View {\n Stage stage=Stage::Idle;\n bool actions=false,presets=false,volumeEdit=false,speaker=false,offline=false;\n bool previewPending=false,previewBusy=false,previewed=false,modeMenu=false;\n Js8Mode::Mode mode=Js8Mode::Mode::Normal;uint8_t modeChoice=0;\n uint8_t action=0,preset=0,history=0,volume=0;uint32_t frequency=0;\n const Js8RxService::Status* status=nullptr;const char* error=\"\";\n};\n}\n",
  "ui_test.cpp": "#include \"digital/js8/Js8Ui.h\"\n#include <cassert>\n#include <iostream>\n#include <fstream>\n#include <string>\n#include <vector>\n#include <cstring>\n\nstruct Canvas {\n struct Text { std::string text;int x,y,w,h;uint16_t color; std::string font; };\n std::vector<Text> texts;\n std::vector<int> dividers;\n const lgfx::IFont* font=&lgfx::fonts::Font0;\n Datum datum=TL_DATUM;uint16_t colour=0xffff;\n void fillScreen(uint16_t) {texts.clear();dividers.clear();}\n void setFont(const lgfx::IFont* f){font=f;}\n void setTextDatum(Datum d){datum=d;}\n void setTextColor(uint16_t c){colour=c;}\n int textWidth(const char* s) {\n   int w=0;std::size_t n=std::strlen(s);\n   for(std::size_t i=0;i<n;){\n     auto len=Js8Chat::glyphBytes(s+i,n-i);\n     assert(len);\n     // Deliberately simple font metrics. Checks coordinates, not real glyph shapes.\n     w+=font->width+(font->height>=16 && len==1 && (* (s+i)=='W'||*(s+i)=='M')?2:0);\n     i+=len;\n   }\n   return w;\n }\n int drawString(const char* s,int x,int y){\n   int w=textWidth(s),h=font->height;\n   if(datum==TR_DATUM)x-=w;\n   else if(datum==BC_DATUM){x-=w/2;y-=h;}\n   else if(datum==MC_DATUM){x-=w/2;y-=h/2;}\n   if(x<0||y<0||x+w>320||y+h>170) {\n     std::cerr<<\"out of screen \"<<s<<\" @ \"<<x<<\",\"<<y<<\" \"<<w<<\"x\"<<h<<\"\\n\";\n     std::abort();\n   }\n   texts.push_back({s,x,y,w,h,colour,font->name});return w;\n }\n void rectangle(int x,int y,int w,int h){\n   assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=320&&y+h<=170);\n }\n void drawRect(int x,int y,int w,int h,uint16_t){rectangle(x,y,w,h);}\n void fillRect(int x,int y,int w,int h,uint16_t){rectangle(x,y,w,h);}\n void drawFastHLine(int x,int y,int w,uint16_t){rectangle(x,y,w,1);dividers.push_back(y);}\n bool has(const std::string& str) const {for(auto &t:texts)if(t.text==str)return true;return false;}\n std::vector<Text> body()const {\n   std::vector<Text> a;for(auto &t:texts)if(t.y>=Js8Chat::kTop&&t.y<Js8Chat::kBottom&&t.color==CwMenuUi::kWhite)a.push_back(t);return a;\n }\n size_t headers()const{size_t n=0;for(auto&t:texts)if(t.y>=Js8Chat::kTop&&t.y<Js8Chat::kBottom&&t.text[0]=='#')++n;return n;}\n void exportTrace(const char* file) const{\n   std::ofstream out(file);\n   for(auto&t:texts)out<<t.x<<'\\t'<<t.y<<'\\t'<<t.w<<'\\t'<<t.h<<'\\t'<<t.color<<'\\t'<<t.font<<'\\t'<<t.text<<'\\n';\n }\n};\nint main(int argc,char**argv){\n Canvas c;Js8RxService::Status s;Js8Session::View v;\n v.stage=Js8Session::Stage::Active;v.frequency=7078;v.status=&s;\n s.utc=true;s.dictionary=Js8DictionaryStorage::State::Ready;s.decoding=true;s.fillPercent=100;\n Js8Ui::draw(c,v);assert(c.has(GalaxyLocale::DecoderText::WaitJs8));assert(c.headers()==0);assert(c.has(\"WIN 0\")&&c.has(\"CAND --\"));\n s.windows=12;s.dropped=1;s.lastCandidates=4;s.lastVerified=0;s.decodeMs=4299;s.lastResult=true;\n Js8Ui::draw(c,v);assert(c.has(\"WIN 12\")&&c.has(\"DROP 1\")&&c.has(\"CAND 4\")&&c.has(\"CRC 0\")&&c.has(\"DEC 4.2 s\"));\n // Invented sample records, not an RF claim. Newest first.\n s.count=3;s.frames=3;v.mode=Js8Mode::Mode::Auto;\n const char* msg[]={\"TEST-A: CQ\",\"TEST-B: SNR?\",\"TEST-C: HELLO\"};\n for(size_t i=0;i<3;++i){std::strcpy(s.lines[i].text,msg[i]);s.lines[i].sequence=i+1;s.lines[i].offsetHz=1000+i*100;s.lines[i].mode=static_cast<Js8Mode::Mode>(i);}\n Js8Ui::draw(c,v);assert(c.headers()==3);auto b=c.body();assert(b.size()==3);\n for(size_t i=0;i<3;++i)assert(b[i].text==msg[2-i]);\n assert(c.has(\"#3  FAST  1200 Hz   1/1\"));\n if(argc>1)c.exportTrace(argv[1]);\n // Mixed five speed labels, six maximum records, each 255 ASCII bytes.\n s.count=6;s.frames=6;v.mode=Js8Mode::Mode::Auto;\n for(size_t i=0;i<6;++i){\n   for(size_t j=0;j<255;++j)s.lines[i].text[j]=char('A'+(i+j)%26);\n   s.lines[i].text[255]=0;s.lines[i].sequence=i+1;s.lines[i].offsetHz=900+100*i;s.lines[i].mode=static_cast<Js8Mode::Mode>(i%5);\n }\n const auto pages=Js8Chat::totalPages(s.lines,s.count);assert(pages==24);\n std::string actual[6];\n for(size_t i=0;i<pages;++i){\n   v.history=i;Js8Ui::draw(c,v);\n   auto loc=Js8Chat::locate(s.lines,s.count,i);\n   assert(loc.valid);\n   auto expected=Js8Chat::page(s.lines[loc.line].text,sizeof(s.lines[loc.line].text),loc.page);\n   b=c.body();assert(b.size()>=expected.rowCount);\n   if(argc>2 && i==0)c.exportTrace(argv[2]);\n   for(size_t row=0;row<expected.rowCount;++row){\n     assert(b[row].text==expected.rows[row].text);\n     actual[loc.line]+=b[row].text;\n   }\n   assert(c.headers()>=1&&c.headers()<=3);\n   // Last text row and all separators stay above footer.\n   for(auto&t:b)assert(t.y+t.h<=Js8Chat::kBottom);\n   for(int y:c.dividers)assert(y<Js8Chat::kBottom);\n }\n for(size_t i=0;i<6;++i)assert(actual[i]==s.lines[i].text);\n // Unicode sample with boundaries, no split UTF-8 character.\n std::strcpy(s.lines[5].text,\"TEST-D: äöü € Привет\");\n v.history=0;Js8Ui::draw(c,v);assert(c.has(\"TEST-D: äöü € Привет\"));\n // Out-of-range position safely does not render history (real controller clamps).\n v.history=255;Js8Ui::draw(c,v);assert(c.headers()==0);\n std::cout<<\"PASS \"<<GalaxyLocale::code()<<\": empty, 3 short blocks, 24 pages covering 1530 bytes; Unicode and stale index. All mock drawing bounds OK.\\n\";\n}\n"
}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview-dir", type=Path, help="optionally save simulated text draw traces")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="js8-chat-ui-host-") as work:
        work = Path(work)
        for path in HEADERS:
            target = work / BASE / path
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / BASE / path, target)
        for path, content in MOCKS.items():
            target = work / (path if path == "ui_test.cpp" else BASE / path)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(content, encoding="utf-8")
        for lang in range(4):
            binary = work / f"ui_test_{lang}"
            subprocess.run(["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-pedantic", f"-DGALAXY_LOCALE={lang}", "-I", str(work / BASE),
                            str(work / "ui_test.cpp"), "-o", str(binary)], check=True)
            short, long = work / f"trace_{lang}.tsv", work / f"trace_long_{lang}.tsv"
            subprocess.run([str(binary), str(short), str(long)], check=True)
            if args.preview_dir:
                args.preview_dir.mkdir(parents=True, exist_ok=True)
                for trace in (short, long):
                    shutil.copyfile(trace, args.preview_dir / trace.name)

if __name__ == "__main__":
    main()
