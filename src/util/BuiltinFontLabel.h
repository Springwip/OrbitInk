#pragma once

#include <I18n.h>
#if CROSSINK_SCALABLE_FONTS
#include <ScalableBuiltins.h>
#endif

#include <string>

#include "FontFamilyLabel.h"

// Bitter is a built-in choice backed by the SD pack on scalable builds; say so
// when the pack is missing, since the reader then falls back to Lexend Deca.
inline std::string builtinBitterLabel() {
#if CROSSINK_SCALABLE_FONTS
  if (!scalableBuiltinSdPackPresent()) return I18N.get(StrId::STR_BITTER_PACK_MISSING);
#endif
  return fontFamilyLabel(I18N.get(StrId::STR_BITTER), BUILTIN_FONT_POINT_SIZE_RANGE);
}
