#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace DecoderTextLayout {
// CW, RTTY, NAVTEX, PSK and Olivia/Contestia display bounded ASCII streams.
// The largest current service text buffer supplies at most 512 bytes.
// Keep the three most recent visual lines, wrapping with the actual drawing font.
constexpr std::size_t kMaxInput = 512;
constexpr std::size_t kColumns = 64;
constexpr std::size_t kRows = 3;
constexpr int kLeft = 14;
constexpr int kWidth = 292;
constexpr int kTop = 61;
constexpr int kRowStep = 28;
struct Lines {
  char text[kRows][kColumns + 1]{};
  std::size_t count = 0;
  void add(const char* line) {
    if (count < kRows) ++count;
    else std::memmove(text[0], text[1], (kRows - 1) * sizeof(text[0]));
    std::memcpy(text[count - 1], line, sizeof(text[0]));
  }
};

template<class Measure> Lines wrap(const char* decoded, Measure measure) {
  Lines result;
  if (!decoded) return result;
  char current[kColumns + 1]{};
  std::size_t used = 0;
  auto finish = [&]() {
    result.add(current);
    std::memset(current, 0, sizeof(current));
    used = 0;
  };
  for (std::size_t i = 0; i < kMaxInput && decoded[i]; ++i) {
    const auto ch = static_cast<unsigned char>(decoded[i]);
    if (ch == '\n') { finish(); continue; }
    if (ch < 32 || ch > 126) continue; // Only ordinary ASCII; never draw controls.
    if (used == kColumns) finish();
    current[used] = static_cast<char>(ch);
    current[used + 1] = 0;
    if (measure(current) > kWidth) {
      current[used] = 0;
      if (used) finish();
      current[0] = static_cast<char>(ch);
      current[1] = 0;
      if (measure(current) > kWidth) { current[0] = 0; continue; }
      used = 1;
    } else ++used;
  }
  if (used) finish();
  return result;
}
// Streaming pages previously wrapped at spaces. Keep that behavior, but use
// measured pixel width and retain every printable byte in the newest rows.
// A long word is split only if it cannot fit on a single row.
template<class Measure> Lines wrapWords(const char* decoded, Measure measure) {
  Lines result;
  if (!decoded) return result;
  char current[kColumns+1]{};
  std::size_t used=0;
  auto finish=[&]() {
    result.add(current);
    std::memset(current,0,sizeof(current));
    used=0;
  };
  auto breakLine=[&]() {
    // Prefer the last existing space after non-space text. Keep the
    // separator in the committed line, so no printable bytes are lost.
    std::size_t cut=used;
    bool seenText=false;
    for(std::size_t j=0;j<used;++j) {
      if(current[j]!=' ') seenText=true;
      else if(seenText) cut=j+1;
    }
    if(!cut||cut==used) {finish();return;}
    char completed[kColumns+1]{};
    std::memcpy(completed,current,cut);
    // The font is normally additive; still measure the prefix itself.
    if(measure(completed)>kWidth){finish();return;}
    result.add(completed);
    const auto remaining=used-cut;
    std::memmove(current,current+cut,remaining);
    used=remaining;
    std::memset(current+used,0,sizeof(current)-used);
  };
  for(std::size_t i=0;i<kMaxInput&&decoded[i];++i) {
    const auto ch=static_cast<unsigned char>(decoded[i]);
    if(ch=='\n'){finish();continue;}
    if(ch<32||ch>126)continue;
    for(;;) {
      if(used<kColumns) {
        current[used]=static_cast<char>(ch);
        current[used+1]=0;
        if(measure(current)<=kWidth){++used;break;}
        current[used]=0;
      }
      if(!used)break; // even one glyph cannot fit
      breakLine(); // reduces used by at least one, or resets to zero
    }
  }
  if(used)finish();
  return result;
}
} // namespace DecoderTextLayout
