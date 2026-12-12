#pragma once

#include <builtinFonts/ui_symbols_10.h>
#include <builtinFonts/ui_symbols_14.h>

#if !CROSSINK_SCALABLE_FONTS
// Built-in reading fonts retain the PHM fallback ranges but exclude emoticons.
#include <builtinFonts/bitter_10_bold.h>
#include <builtinFonts/bitter_10_bolditalic.h>
#include <builtinFonts/bitter_10_italic.h>
#include <builtinFonts/bitter_10_regular.h>
#include <builtinFonts/bitter_12_bold.h>
#include <builtinFonts/bitter_12_bolditalic.h>
#include <builtinFonts/bitter_12_italic.h>
#include <builtinFonts/bitter_12_regular.h>
#include <builtinFonts/bitter_14_bold.h>
#include <builtinFonts/bitter_14_bolditalic.h>
#include <builtinFonts/bitter_14_italic.h>
#include <builtinFonts/bitter_14_regular.h>
#include <builtinFonts/bitter_16_bold.h>
#include <builtinFonts/bitter_16_bolditalic.h>
#include <builtinFonts/bitter_16_italic.h>
#include <builtinFonts/bitter_16_regular.h>
#include <builtinFonts/lexenddeca_10_bold.h>
#include <builtinFonts/lexenddeca_10_bolditalic.h>
#include <builtinFonts/lexenddeca_10_italic.h>
#include <builtinFonts/lexenddeca_10_regular.h>
#include <builtinFonts/lexenddeca_12_bold.h>
#include <builtinFonts/lexenddeca_12_bolditalic.h>
#include <builtinFonts/lexenddeca_12_italic.h>
#include <builtinFonts/lexenddeca_12_regular.h>
#include <builtinFonts/lexenddeca_14_bold.h>
#include <builtinFonts/lexenddeca_14_bolditalic.h>
#include <builtinFonts/lexenddeca_14_italic.h>
#include <builtinFonts/lexenddeca_14_regular.h>
#include <builtinFonts/lexenddeca_16_bold.h>
#include <builtinFonts/lexenddeca_16_bolditalic.h>
#include <builtinFonts/lexenddeca_16_italic.h>
#include <builtinFonts/lexenddeca_16_regular.h>

#endif

// UI fonts - no emoji or PHM variants.
#include <builtinFonts/inter_10_bold.h>
#include <builtinFonts/inter_10_regular.h>
#include <builtinFonts/inter_12_bold.h>
#include <builtinFonts/inter_12_regular.h>
#include <builtinFonts/inter_8_regular.h>
// High-density panels (Metalio E-Ink 4 Plus, 297 ppi): the same UI at about
// 1.37x. Unreferenced faces cost no flash elsewhere (internal linkage).
#include <builtinFonts/inter_11_regular.h>
#include <builtinFonts/inter_14_bold.h>
#include <builtinFonts/inter_14_regular.h>
#include <builtinFonts/inter_16_bold.h>
#include <builtinFonts/inter_16_regular.h>
// The Home's big numbers: Inter Bold digits, %, +, h, m and a few signs only.
#include <builtinFonts/display_19_bold.h>
#include <builtinFonts/display_24_bold.h>
#include <builtinFonts/title_14_bold.h>
#include <builtinFonts/title_18_bold.h>
