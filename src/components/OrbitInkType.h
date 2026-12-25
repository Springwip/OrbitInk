#pragma once

#include "UiFonts.h"
#include "fontIds.h"

// The interface's type roles, as font IDs. The EEGO A4 sets them in its bitmap faces; callers
// pass the bold style where a role is bold. The Metalio E-Ink 4 Plus sets each one in the exact
// face, pixels and letter-spacing of its design (interface v10), whatever the style.
namespace OrbitInkType {
#if ORBITINK_UI_DENSITY_HIGH
inline int pageTitle() { return uiFont(UiFace::Title660, 64, -28); }
inline int backTitle() { return uiFont(UiFace::Title660, 55, -28); }  // beside a back arrow
inline int sectionTitle() { return uiFont(UiFace::Title660, 37, -20); }
inline int bookTitle() { return uiFont(UiFace::Title700, 29, -20); }  // under a cover
inline int status() { return uiFont(UiFace::Sans530, 24); }
inline int navLabel(const bool active) { return uiFont(active ? UiFace::Sans700 : UiFace::Sans500, 23); }
inline int kicker() { return uiFont(UiFace::Sans600, 21, 65, true); }
inline int groupLabel() { return uiFont(UiFace::Sans600, 23, 80); }
inline int rowLabel() { return uiFont(UiFace::Sans600, 30); }
inline int body() { return uiFont(UiFace::Sans530, 30); }
inline int strong() { return uiFont(UiFace::Sans700, 30); }
inline int meta() { return uiFont(UiFace::Sans500, 26, 0, true); }
inline int metaStrong() { return uiFont(UiFace::Sans700, 26); }
inline int note() { return uiFont(UiFace::Sans500, 23, 0, true); }
inline int link() { return uiFont(UiFace::Sans600, 25); }
inline int action() { return uiFont(UiFace::Sans700, 29); }         // a main action
inline int actionOutline() { return uiFont(UiFace::Sans700, 26); }  // a quiet one
inline int dialogTitle() { return uiFont(UiFace::Title660, 38, -20); }
inline int figure() { return uiFont(UiFace::Title700, 46, -24); }
inline int synopsis() { return uiFont(UiFace::Text455, 31); }
#else
constexpr int pageTitle() { return SERIF_FONT_ID; }
constexpr int backTitle() { return SERIF_FONT_ID; }
constexpr int sectionTitle() { return TITLE_FONT_ID; }
constexpr int rowLabel() { return UI_12_FONT_ID; }
constexpr int meta() { return SMALL_FONT_ID; }
constexpr int link() { return SMALL_FONT_ID; }
#endif
}  // namespace OrbitInkType
