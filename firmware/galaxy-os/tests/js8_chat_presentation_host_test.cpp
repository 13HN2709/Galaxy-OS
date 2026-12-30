#include "../src/digital/js8/Js8ChatPresentation.h"
#include "../src/digital/js8/Js8ReceptionDiagnostics.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

struct Line { char text[256]{}; };
int main() {
  using namespace Js8Chat;
  Line lines[6]{};
  std::strcpy(lines[0].text,"DL1ABC CQ");
  std::strcpy(lines[1].text,"DL2XYZ TEST");
  std::strcpy(lines[2].text,"DL3TEST: HELLO");
  assert(totalPages(lines,0)==0 && !locate(lines,0,0).valid);
  assert(totalPages(lines,3)==3);
  assert(locate(lines,3,0).line==2 && locate(lines,3,2).line==0);
  assert(!locate(lines,3,3).valid);
  int y=kTop;
  for (int i=0;i<3;++i) {
    assert(fits(y,1)); y+=blockHeight(1);
  }
  assert(!fits(y,1));
  assert(fits(kTop,3) && fits(kTop+blockHeight(3),1));
  assert(!fits(kTop+blockHeight(3),2));

  // 255 byte ASCII record: navigate all pages, reconstruct without omission.
  std::string original;
  for (int i=0;i<255;++i) original.push_back(char('A'+i%26));
  std::memcpy(lines[3].text,original.c_str(),original.size()+1);
  assert(pages(lines[3].text,256)==4 && totalPages(lines,4)==7);
  std::string restored;
  for (std::size_t i=0;i<4;++i) {
    const auto loc=locate(lines,4,i);
    assert(loc.valid && loc.line==3 && loc.page==i && loc.pages==4);
    const auto pg=page(lines[3].text,256,i);
    for (std::size_t row=0;row<pg.rowCount;++row) restored+=pg.rows[row].text;
  }
  assert(restored==original);
  assert(locate(lines,4,4).line==2);
  assert(page(lines[3].text,256,4).rowCount==0);

  // UTF-8 2/3/4-byte glyphs exactly on row/page boundaries.
  std::string multi(23,'X');
  multi+="ä€😀";
  for (int i=0;i<60;++i) multi+="z";
  multi+="€";
  restored.clear();
  for (std::size_t i=0;i<pages(multi.data(),multi.size());++i) {
    const auto pg=page(multi.data(),multi.size(),i);
    for (std::size_t row=0;row<pg.rowCount;++row) restored+=pg.rows[row].text;
  }
  assert(restored==multi);
  const auto pg=page(multi.data(),multi.size(),0);
  assert(std::string(pg.rows[0].text)==std::string(23,'X')+"ä");
  assert(std::string(pg.rows[1].text).find("€😀")==0);

  // Missing NUL, truncated UTF-8 and control bytes never overread or mutate.
  const char truncated[]={char(0xf0),char(0x9f)};
  assert(glyphCount(truncated,sizeof(truncated))==2);
  assert(page(truncated,sizeof(truncated),0).rowCount==1);
  const char control[]={'A','\n','B','\r','C'};
  assert(std::string(page(control,sizeof(control),0).rows[0].text)=="A B C");
  assert(page("",1,0).rowCount==0);
  assert(totalPages(lines,999)==9);
  const auto pending=Js8ReceptionDiagnostics::format(0,0,0,false,20,7,987);
  assert(std::string(pending.left[0])=="WIN 0" && std::string(pending.left[1])=="OK 0");
  assert(std::string(pending.right[0])=="CAND --" && std::string(pending.right[1])=="CRC --" && std::string(pending.right[2])=="DEC --");
  const auto stats=Js8ReceptionDiagnostics::format(12345,678,3,true,4,0,4299);
  assert(std::string(stats.left[0])=="WIN 12345" && std::string(stats.left[2])=="DROP 3");
  assert(std::string(stats.right[0])=="CAND 4" && std::string(stats.right[1])=="CRC 0" && std::string(stats.right[2])=="DEC 4.2 s");
  const auto bounds=Js8ReceptionDiagnostics::format(UINT32_MAX,UINT32_MAX,UINT32_MAX,true,UINT16_MAX,UINT16_MAX,UINT32_MAX);
  assert(std::string(bounds.left[0])=="WIN 4294967295" && std::string(bounds.right[0])=="CAND 65535");
  assert(std::string(bounds.right[2])=="DEC 4294967.2 s");
  std::cout<<"JS8 chat presentation and reception diagnostics tests passed\n";
}
