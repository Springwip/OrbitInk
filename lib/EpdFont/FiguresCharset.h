#pragma once

#include <cstring>

// The characters the built-in figures fonts (builtinFonts/figures_*_bold.h) carry: the
// BookOrbit Home's big numbers, such as "12", "64%", "3h 12m", "8/40" or "<1m". Keep
// in step with the intervals in scripts/convert-builtin-fonts.sh.
namespace figures_charset {

constexpr char kCharacters[] = " %+,-./0123456789:<hm";

// True when every character of text has a glyph in the figures fonts.
inline bool fits(const char* text) {
  if (text == nullptr || *text == '\0') return false;
  for (; *text != '\0'; ++text) {
    if (std::strchr(kCharacters, *text) == nullptr) return false;
  }
  return true;
}

}  // namespace figures_charset
