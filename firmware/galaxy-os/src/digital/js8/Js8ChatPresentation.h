#pragma once
// Presentation only: paginate copied decoded text, never touch decoder or storage.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Js8Chat {
constexpr std::size_t kGlyphsPerRow = 24;
constexpr std::size_t kRowsPerPage = 3;
constexpr std::size_t kGlyphsPerPage = kGlyphsPerRow * kRowsPerPage;
constexpr std::size_t kRowBytes = 4 * kGlyphsPerRow + 1;
constexpr std::size_t kMaxVisible = 3;
constexpr int kTop = 58, kBottom = 159, kHeader = 11, kRowHeight = 17, kGap = 3;
struct Row { char text[kRowBytes]{}; };
struct Page { Row rows[kRowsPerPage]{}; std::size_t rowCount = 0; };
struct Location {
  bool valid = false;
  std::size_t line = 0, page = 0, pages = 0;
};

// Only inspect the explicitly bounded text array. Preserve valid UTF-8 code
// units together, even if a glyph is unavailable in the selected LCD font.
inline std::size_t glyphBytes(const char* p, std::size_t remaining) {
  if (!remaining || !*p) return 0;
  const auto lead = static_cast<uint8_t>(*p);
  std::size_t n = lead >= 0xc2 && lead <= 0xdf ? 2 :
                  lead >= 0xe0 && lead <= 0xef ? 3 :
                  lead >= 0xf0 && lead <= 0xf4 ? 4 : 1;
  if (n > remaining) return 1;
  for (std::size_t i = 1; i < n; ++i)
    if ((static_cast<uint8_t>(p[i]) & 0xc0) != 0x80) return 1;
  return n;
}
inline std::size_t glyphCount(const char* text, std::size_t capacity) {
  std::size_t offset = 0, glyphs = 0;
  while (offset < capacity) {
    const auto n = glyphBytes(text + offset, capacity - offset);
    if (!n) break;
    offset += n; ++glyphs;
  }
  return glyphs;
}
inline std::size_t pages(const char* text, std::size_t capacity) {
  const auto n = glyphCount(text, capacity);
  return n ? (n + kGlyphsPerPage - 1) / kGlyphsPerPage : 1;
}
inline Page page(const char* text, std::size_t capacity, std::size_t index) {
  Page result{};
  if (index >= pages(text, capacity)) return result;
  std::size_t offset = 0;
  for (std::size_t i = 0; i < index * kGlyphsPerPage; ++i) {
    const auto n = glyphBytes(text + offset, capacity - offset);
    if (!n) return result;
    offset += n;
  }
  for (std::size_t row = 0; row < kRowsPerPage; ++row) {
    std::size_t used = 0;
    for (std::size_t i = 0; i < kGlyphsPerRow && offset < capacity; ++i) {
      const auto n = glyphBytes(text + offset, capacity - offset);
      if (!n) break;
      // Render control characters as spaces; the underlying record is unchanged.
      if (n == 1 && (static_cast<uint8_t>(text[offset]) < 0x20 ||
                     static_cast<uint8_t>(text[offset]) == 0x7f)) {
        result.rows[row].text[used] = ' ';
      } else {
        std::memcpy(result.rows[row].text + used, text + offset, n);
      }
      used += n; offset += n;
    }
    if (!used) break;
    ++result.rowCount;
  }
  return result;
}
template<class Line, std::size_t N>
std::size_t totalPages(const Line (&lines)[N], std::size_t count) {
  if (count > N) count = N;
  std::size_t total = 0;
  for (std::size_t i = 0; i < count; ++i) total += pages(lines[i].text, sizeof(lines[i].text));
  return total;
}
// Newest record first, and pages inside each record in original text order.
template<class Line, std::size_t N>
Location locate(const Line (&lines)[N], std::size_t count, std::size_t position) {
  if (count > N) count = N;
  for (std::size_t i = count; i > 0; --i) {
    const auto n = pages(lines[i - 1].text, sizeof(lines[i - 1].text));
    if (position < n) return {true, i - 1, position, n};
    position -= n;
  }
  return {};
}
inline int blockHeight(std::size_t rows) {
  if (rows > kRowsPerPage) return 0;
  return kHeader + kRowHeight * static_cast<int>(rows ? rows : 1) + kGap;
}
inline bool fits(int y, std::size_t rows) {
  const auto h = blockHeight(rows);
  return h && y >= kTop && y <= kBottom && h <= kBottom - y;
}
}
