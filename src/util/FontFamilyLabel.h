#pragma once

#include <I18n.h>
#include <SdCardFontRegistry.h>
#if CROSSINK_SCALABLE_FONTS
#include <ScalableBuiltins.h>
#endif

#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

#include "../ReaderFontSizeStep.h"

struct FontFamilyPointSizeRange {
  uint8_t first = 0;
  uint8_t last = 0;

  bool isValid() const { return first != 0; }
};

inline constexpr FontFamilyPointSizeRange BUILTIN_FONT_POINT_SIZE_RANGE{
    BUILTIN_READER_FONT_SIZES[0], BUILTIN_READER_FONT_SIZES[std::size(BUILTIN_READER_FONT_SIZES) - 1]};

inline FontFamilyPointSizeRange fontFamilyPointSizeRange(const SdCardFontFamilyInfo& family) {
  if (family.firstSize) return {family.firstSize, family.lastSize};
  if (family.isScalable()) return {8, 22};
  FontFamilyPointSizeRange range;
  for (const auto& file : family.files) {
    if (file.style != 0) continue;
    if (!range.isValid() || file.pointSize < range.first) range.first = file.pointSize;
    if (file.pointSize > range.last) range.last = file.pointSize;
  }
  return range;
}

inline std::string fontFamilyLabel(const std::string_view familyName, const FontFamilyPointSizeRange range) {
  std::string label;
  label.reserve(familyName.size() + 24);
  label.append(familyName.data(), familyName.size());
  if (!range.isValid()) return label;

  label += " (";
  label += std::to_string(range.first);
  if (range.last != range.first) {
    label += "-";
    label += std::to_string(range.last);
  }
  label += "pt";
  label += ")";
  return label;
}

// Bitter is a built-in choice backed by the SD pack on scalable builds; say so
// when the pack is missing, since the reader then falls back to Lexend Deca.
inline std::string builtinBitterLabel() {
#if CROSSINK_SCALABLE_FONTS
  if (!scalableBuiltinSdPackPresent()) return I18N.get(StrId::STR_BITTER_PACK_MISSING);
#endif
  return fontFamilyLabel(I18N.get(StrId::STR_BITTER), BUILTIN_FONT_POINT_SIZE_RANGE);
}
