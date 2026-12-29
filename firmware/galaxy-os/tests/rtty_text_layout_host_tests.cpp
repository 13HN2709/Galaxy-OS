#include "../src/digital/rtty/RttyTextLayout.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
using namespace RttyTextLayout;

// Deliberately non-monospaced representative glyph widths.
// Optional actual font measurement fixture is supplied only by the PC test.
#ifdef RTTY_REAL_FONT
#include "rtty_actual_font_metrics.h"
#else
static int measure(const char* s) {
  int n=0;
  for (; *s; ++s) n+=*s=='W'?17:*s=='I'?6:*s==' '?5:*s=='.'?4:13;
  return n;
}
#endif
static std::vector<std::string> reference(const std::string& stream) {
  std::vector<std::string> rows;
  std::string line;
  for(unsigned char c:stream) {
    if(c=='\n') { rows.push_back(line); line.clear(); continue; }
    if(c<32||c>126) continue;
    std::string next=line+static_cast<char>(c);
    if(next.size()>kColumns||measure(next.c_str())>kWidth) {
      if(!line.empty()) rows.push_back(line);
      line.assign(1,static_cast<char>(c));
    } else line=next;
  }
  if(!line.empty()) rows.push_back(line);
  if(rows.size()>kRows) rows.erase(rows.begin(),rows.end()-kRows);
  return rows;
}
static void check(const std::string& input) {
  auto got=wrap(input.c_str(),measure);
  auto want=reference(input);
  assert(got.count==want.size());
  for(std::size_t i=0;i<got.count;++i) {
    assert(got.text[i]==want[i]);
    assert(measure(got.text[i])<=kWidth);
    assert(kLeft+measure(got.text[i])<=306);
    assert(kTop+int(i)*kRowStep+22<=150);
    assert(std::strlen(got.text[i])<=kColumns);
  }
}
int main() {
  assert(wrap(nullptr,measure).count==0);
  check(""); check("CQ CQ DE TEST"); check("A\n\nB\r\nC\n");
  static_assert(kRows==3 && kTop==61 && kRowStep==28);
  static_assert(kTop-46==154-(kTop+int(kRows-1)*kRowStep+22));
  auto scroll=wrap("A\nB\nC\nD",measure);
  assert(scroll.count==3);
  assert(std::string(scroll.text[0])=="B" && std::string(scroll.text[1])=="C" && std::string(scroll.text[2])=="D");
  check(std::string(34,'W')); // old fixed-count layout exceeds the LCD
  assert(measure(std::string(34,'W').c_str())>kWidth);
  auto wide=wrap(std::string(34,'W').c_str(),measure);
  assert(wide.count>=2);
  std::string rejoined;
  for(std::size_t i=0;i<wide.count;++i) rejoined+=wide.text[i];
  assert(rejoined==std::string(34,'W'));
  check(std::string(512,'W')); check(std::string(512,'I'));
  check(std::string(512,'.')); check(std::string(512,' '));
  check("CQ TEST;#765(, ABCDEFG 1234 WHWMWMWM 73");
  unsigned state=12345;
  for(unsigned trial=0;trial<1000;++trial) {
    std::string s;
    for(unsigned i=0;i<trial%513;++i) {
      state=1664525u*state+1013904223u;
      s+=state%41==0?'\n':static_cast<char>(32+(state%95));
    }
    check(s);
  }
  char bounded[513]; std::memset(bounded,'W',sizeof(bounded));
  auto r=wrap(bounded,measure);
  assert(r.count==kRows); // no NUL needed beyond the documented bound.
  std::printf("RTTY pixel wrap: 1000 mixed streams + fixed-width overflow regression, 3 centered rows, 292 px\n");
}
