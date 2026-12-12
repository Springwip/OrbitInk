#pragma once

#include <cstdint>

// The characters the built-in display fonts (builtinFonts/display_*_bold.h, title_*_bold.h) carry: Inter
// Bold with Basic Latin, Latin-1, the French ligatures, the dashes, quotes, bullet and
// ellipsis (U+2010-2026), the guillemets and the narrow no-break space. They set the OrbitInk screens' big titles ("My
// reading") and the BookOrbit Home's big numbers with their units ("8h 24m", "24 days", "32 / 40"). Keep in step with
// the intervals in scripts/convert-builtin-fonts.sh.
namespace display_charset {

inline bool hasCodepoint(const uint32_t cp) {
  return (cp >= 0x20 && cp <= 0x7E) || (cp >= 0xA0 && cp <= 0xFF) || cp == 0x152 || cp == 0x153 ||
         (cp >= 0x2010 && cp <= 0x2026) || cp == 0x2039 || cp == 0x203A || cp == 0x202F;
}

// True when every character of text (UTF-8) has a glyph in the display fonts.
inline bool fits(const char* text) {
  if (text == nullptr || *text == '\0') return false;
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  while (*p != '\0') {
    uint32_t cp = 0;
    int extra = 0;
    if (*p < 0x80) {
      cp = *p;
    } else if ((*p & 0xE0) == 0xC0) {
      cp = *p & 0x1F;
      extra = 1;
    } else if ((*p & 0xF0) == 0xE0) {
      cp = *p & 0x0F;
      extra = 2;
    } else {
      return false;
    }
    ++p;
    for (int i = 0; i < extra; ++i, ++p) {
      if ((*p & 0xC0) != 0x80) return false;
      cp = (cp << 6) | (*p & 0x3F);
    }
    if (!hasCodepoint(cp)) return false;
  }
  return true;
}

}  // namespace display_charset
