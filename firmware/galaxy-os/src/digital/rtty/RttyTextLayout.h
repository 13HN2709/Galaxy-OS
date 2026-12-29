#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace RttyTextLayout {
// The RTTY service supplies at most 512 ASCII ITA2 bytes, including LF.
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
    if (ch < 32 || ch > 126) continue; // ITA2 is ASCII; never draw controls.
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
} // namespace RttyTextLayout
