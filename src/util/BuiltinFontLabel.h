#pragma once

#include <I18n.h>
#include <ScalableBuiltins.h>

#include <string>

#include "FontFamilyLabel.h"

// Whether Lexend Deca can be offered: always on bitmap builds, only with its SD pack on
// scalable ones. Font lists leave it out otherwise (unless it is the current choice).
inline bool builtinLexendAvailable() { return scalableBuiltinSdPackPresent(); }

// Lexend Deca is a built-in choice backed by the SD pack on scalable builds; say so
// when the pack is missing, since the reader then falls back to Bitter.
inline std::string builtinLexendLabel() {
  if (!scalableBuiltinSdPackPresent()) return I18N.get(StrId::STR_LEXEND_PACK_MISSING);
  return fontFamilyLabel(I18N.get(StrId::STR_LEXEND_DECA), BUILTIN_FONT_POINT_SIZE_RANGE);
}
