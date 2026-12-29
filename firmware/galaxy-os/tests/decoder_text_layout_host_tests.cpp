#include "../src/display/DecoderTextLayout.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
using namespace DecoderTextLayout;
#ifdef RTTY_REAL_FONT
#include "rtty_actual_font_metrics.h"
#else
static int measure(const char* s) {
  int n=0;
  for (; *s; ++s) n+=*s=='W'?17:*s=='I'?6:*s==' '?5:*s=='.'?4:13;
  return n;
}
#endif
// Independent dynamic reference processes the full legal stream, makes
// word breaks only at a fitting separator, and then selects the final rows.
static std::vector<std::string> reference(const std::string& stream) {
    std::vector<std::string> rows;
    std::string line;
    const auto fits=[](const std::string& s){return s.size()<=kColumns&&measure(s.c_str())<=kWidth;};
    for(size_t k=0;k<std::min(stream.size(),kMaxInput);++k) {
        const unsigned char ch=static_cast<unsigned char>(stream[k]);
        if(ch==0)break;
        if(ch=='\n'){rows.push_back(line);line.clear();continue;}
        if(ch<32||ch>126)continue;
        while(!fits(line+static_cast<char>(ch))&&!line.empty()){
            size_t cut=line.size();
            const auto first=line.find_first_not_of(' ');
            const auto last=line.rfind(' ');
            if(first!=std::string::npos&&last!=std::string::npos&&first<last&&fits(line.substr(0,last+1)))cut=last+1;
            rows.push_back(line.substr(0,cut));line.erase(0,cut);
        }
        if(fits(line+static_cast<char>(ch)))line+=static_cast<char>(ch);
    }
    if(!line.empty())rows.push_back(line);
    if(rows.size()>kRows)rows.erase(rows.begin(),rows.end()-kRows);
    return rows;
}
static void check(const std::string& s) {
    const auto got=wrapWords(s.c_str(),measure);
    const auto want=reference(s);
    assert(got.count==want.size()&&got.count<=kRows);
    for(size_t i=0;i<got.count;++i){
        assert(got.text[i]==want[i]);
        assert(measure(got.text[i])<=kWidth);
        assert(kLeft+measure(got.text[i])<=306);
        assert(kTop+int(i)*kRowStep+22<=150);
        assert(std::strlen(got.text[i])<=kColumns);
    }
}
int main() {
    static_assert(kRows==3&&kTop==61&&kRowStep==28);
    assert(wrapWords(nullptr,measure).count==0);
    check("");check("CQ DE TEST 73");check("ZCZC AB12\nWEATHER FORECAST\nNNNN");
    check("A\n\nB\r\nC\n");check("   WORD  MULTIPLE   SPACES AND PUNCTUATION ");
    auto scroll=wrapWords("A\nB\nC\nD",measure);
    assert(scroll.count==3&&std::string(scroll.text[0])=="B"&&std::string(scroll.text[2])=="D");
    // 34 wide glyphs previously drew off the right end. Preserve every byte
    // when the full stream fits the visible three rows.
    const std::string wide(34,'W');
    assert(measure(wide.c_str())>kWidth);
    const auto got=wrapWords(wide.c_str(),measure);
    std::string joined;for(size_t i=0;i<got.count;++i)joined+=got.text[i];
    assert(joined==wide&&got.count>=2);
    // Create a word that fits its own row, but not after a prior word.
    std::string first;
    while(measure((first+"W WW").c_str())<=kWidth) first+='W';
    const std::string phrase=first+" WW";
    assert(measure((phrase+"W").c_str())>kWidth);
    const auto word=wrapWords((phrase+"W").c_str(),measure);
    assert(word.count==2&&std::string(word.text[1])=="WWW");
    for(char ch:{'W','I',' ','.'})check(std::string(512,ch));
    unsigned state=0x789124;
    for(unsigned n=0;n<1500;++n){
        std::string s;
        const size_t maxBytes=(n%4==0)?192:(n%4==1)?384:512;
        for(size_t i=0;i<n%(maxBytes+1);++i){
            state=1664525u*state+1013904223u;
            s+=state%29==0?'\n':state%7==0?' ':static_cast<char>(32+(state%95));
        }
        check(s);
    }
    char bounded[512];std::memset(bounded,'W',sizeof(bounded));
    assert(wrapWords(bounded,measure).count==3);
    const auto impossible=wrapWords("ABC",[](const char* s){return *s?1000:0;});
    assert(impossible.count==0);
    std::printf("Shared decoder stream layout: 1500 mixed cases, 3 measured rows, word breaks and scroll verified\n");
}
