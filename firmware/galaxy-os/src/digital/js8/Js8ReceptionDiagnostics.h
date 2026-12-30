#pragma once
#include <cstdint>
#include <cstdio>

// Presentation only. WIN/OK/DROP count completed windows, verified frames and
// unavailable window buffers since service prepare; CAND/CRC/DEC describe the
// last completed result in the current capture generation, not RF signal level.
namespace Js8ReceptionDiagnostics {
struct Panel {
  char left[3][24]{};
  char right[3][24]{};
};
inline Panel format(uint32_t windows,uint32_t frames,uint32_t dropped,
                    bool lastResult,uint16_t candidates,uint16_t verified,uint32_t decodeMs){
  Panel p{};
  std::snprintf(p.left[0],sizeof(p.left[0]),"WIN %lu",static_cast<unsigned long>(windows));
  std::snprintf(p.left[1],sizeof(p.left[1]),"OK %lu",static_cast<unsigned long>(frames));
  std::snprintf(p.left[2],sizeof(p.left[2]),"DROP %lu",static_cast<unsigned long>(dropped));
  if(lastResult){
    std::snprintf(p.right[0],sizeof(p.right[0]),"CAND %u",static_cast<unsigned>(candidates));
    std::snprintf(p.right[1],sizeof(p.right[1]),"CRC %u",static_cast<unsigned>(verified));
    std::snprintf(p.right[2],sizeof(p.right[2]),"DEC %lu.%lu s",
      static_cast<unsigned long>(decodeMs/1000u),static_cast<unsigned long>((decodeMs%1000u)/100u));
  }else{
    std::snprintf(p.right[0],sizeof(p.right[0]),"CAND --");
    std::snprintf(p.right[1],sizeof(p.right[1]),"CRC --");
    std::snprintf(p.right[2],sizeof(p.right[2]),"DEC --");
  }
  return p;
}
}
