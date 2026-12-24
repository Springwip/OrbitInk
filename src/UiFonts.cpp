#include "UiFonts.h"

#include <Arduino.h>
#include <EpdFont.h>
#include <EpdFontFamily.h>
#include <GfxRenderer.h>
#include <InflateStream.h>
#include <Logging.h>
#include <UiFontPack.generated.h>
#include <builtinFonts/all.h>

#include <cstdlib>
#include <iterator>
#include <new>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_heap_caps.h>
#endif

#include "fontIds.h"

namespace {
// Fonts
// The UI faces keep their glyph, interval and kerning tables in flash, but
// their bitmaps ship deflated (scripts/build_ui_font_pack.py, lossless) and are
// inflated into PSRAM by inflateUiFonts() before the first draw. withoutBitmap()
// runs at compile time, so the raw bitmap arrays are never linked, and the
// bitmap-less EpdFontData stays in flash until inflateUiFonts() points each
// EpdFont at a PSRAM copy that carries the inflated bitmap.
constexpr EpdFontData withoutBitmap(EpdFontData data) {
  data.bitmap = nullptr;
  return data;
}
struct UiFontPackFace {
  EpdFont* font;
  const uint8_t* deflate;
  size_t deflateBytes;
  size_t bytes;
  uint32_t hash;
  const char* name;
};
#define UI_FONT_PACK_DATA(face) constexpr EpdFontData face##Packed = withoutBitmap(face);
#define UI_FONT_PACK_FACE(font, face) \
  UiFontPackFace { &font, face##BitmapDeflate, sizeof(face##BitmapDeflate), face##BitmapBytes, face##BitmapHash, #face }

#if ORBITINK_UI_DENSITY_HIGH
// 297 ppi panel: Instrument Sans and Newsreader, larger (8->11, 10->13, 12->15 pt), under
// the same font IDs, so the themes keep their roles.
UI_FONT_PACK_DATA(instrument_11_regular)
UI_FONT_PACK_DATA(instrument_11_bold)
UI_FONT_PACK_DATA(instrument_13_regular)
UI_FONT_PACK_DATA(instrument_13_bold)
UI_FONT_PACK_DATA(instrument_15_regular)
UI_FONT_PACK_DATA(instrument_15_bold)
EpdFont smallFont(&instrument_11_regularPacked);
EpdFont smallBoldFont(&instrument_11_boldPacked);
EpdFontFamily smallFontFamily(&smallFont, &smallBoldFont);

const EpdFont uiSymbols10Font(&ui_symbols_14);

EpdFont ui10RegularFont(&instrument_13_regularPacked);
EpdFont ui10BoldFont(&instrument_13_boldPacked);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont ui12RegularFont(&instrument_15_regularPacked);
EpdFont ui12BoldFont(&instrument_15_boldPacked);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont displayFont(&display_24_bold);
EpdFont titleFont(&title_18_bold);
EpdFont serifFont(&serif_26_bold);
EpdFont bookTitleFont(&serif_14_bold);
EpdFont bookTextFont(&serif_15_regular);
EpdFontFamily bookTitleFontFamily(&bookTextFont, &bookTitleFont);
// Digits only: the big day number of the Agenda sleep screen.
EpdFont serifDigitsFont(&serif_digits_112);
// Its bold: My reading's total, a duration.
EpdFont serifDigitsBoldFont(&serif_digits_44_bold);

const UiFontPackFace uiFontPackFaces[] = {
    UI_FONT_PACK_FACE(smallFont, instrument_11_regular),       UI_FONT_PACK_FACE(smallBoldFont, instrument_11_bold),
    UI_FONT_PACK_FACE(ui10RegularFont, instrument_13_regular), UI_FONT_PACK_FACE(ui10BoldFont, instrument_13_bold),
    UI_FONT_PACK_FACE(ui12RegularFont, instrument_15_regular), UI_FONT_PACK_FACE(ui12BoldFont, instrument_15_bold)};
#else
UI_FONT_PACK_DATA(inter_8_regular)
UI_FONT_PACK_DATA(inter_8_bold)
UI_FONT_PACK_DATA(inter_10_regular)
UI_FONT_PACK_DATA(inter_10_bold)
UI_FONT_PACK_DATA(inter_12_regular)
UI_FONT_PACK_DATA(inter_12_bold)
EpdFont smallFont(&inter_8_regularPacked);
EpdFont smallBoldFont(&inter_8_boldPacked);
EpdFontFamily smallFontFamily(&smallFont, &smallBoldFont);

const EpdFont uiSymbols10Font(&ui_symbols_10);

EpdFont ui10RegularFont(&inter_10_regularPacked);
EpdFont ui10BoldFont(&inter_10_boldPacked);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont ui12RegularFont(&inter_12_regularPacked);
EpdFont ui12BoldFont(&inter_12_boldPacked);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont, nullptr, nullptr, &uiSymbols10Font);

EpdFont displayFont(&display_19_bold);
EpdFont titleFont(&title_14_bold);
EpdFont serifFont(&serif_19_bold);
EpdFont serifDigitsFont(&serif_digits_80);
EpdFont& serifDigitsBoldFont = serifDigitsFont;

const UiFontPackFace uiFontPackFaces[] = {
    UI_FONT_PACK_FACE(smallFont, inter_8_regular),        UI_FONT_PACK_FACE(smallBoldFont, inter_8_bold),
    UI_FONT_PACK_FACE(ui10RegularFont, inter_10_regular), UI_FONT_PACK_FACE(ui10BoldFont, inter_10_bold),
    UI_FONT_PACK_FACE(ui12RegularFont, inter_12_regular), UI_FONT_PACK_FACE(ui12BoldFont, inter_12_bold)};
#endif
// Design-system roles (docs/interface-concept/design-system.md): DISPLAY is the number role
// (Inter Bold, tabular figures), TITLE the book-title role (ChareInk7 Bold); both Latin only,
// the same face for both styles.
EpdFontFamily displayFontFamily(&displayFont, &displayFont);
EpdFontFamily titleFontFamily(&titleFont, &titleFont);
// SERIF is the heading role (ChareInk7 Bold, OFL). Each face fills every style.
EpdFontFamily serifFontFamily(&serifFont, &serifFont);
EpdFontFamily serifDigitsFontFamily(&serifDigitsFont, &serifDigitsBoldFont);

uint32_t uiFontPackHash(const uint8_t* data, const size_t size) {
  uint32_t value = 2166136261u;
  for (size_t i = 0; i < size; ++i) value = (value ^ data[i]) * 16777619u;
  return value;
}
}  // namespace

// Inflated UI faces live for the whole run (the UI always draws with them):
// one block per face holds a copy of its EpdFontData followed by the bitmap.
// PSRAM first; internal RAM only where there is no PSRAM (simulator) or as a
// last resort. A face that still cannot be inflated borrows a working face,
// so menus stay readable instead of drawing nothing.
void inflateUiFonts() {
  static bool done = false;
  if (done) return;
  done = true;
  const unsigned long started = millis();
  constexpr size_t header = (sizeof(EpdFontData) + 3u) & ~size_t(3u);
  size_t total = 0;
  const EpdFontData* working = nullptr;
  bool failed[std::size(uiFontPackFaces)] = {};
  InflateStream stream;
  for (size_t i = 0; i < std::size(uiFontPackFaces); ++i) {
    const UiFontPackFace& face = uiFontPackFaces[i];
    uint8_t* block = nullptr;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    // Owned for the life of the firmware run; never freed.
    block = static_cast<uint8_t*>(heap_caps_malloc(header + face.bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!block) block = static_cast<uint8_t*>(heap_caps_malloc(header + face.bytes, MALLOC_CAP_DEFAULT));
#else
    block = static_cast<uint8_t*>(std::malloc(header + face.bytes));  // Owned for the whole simulator run.
#endif
    uint8_t* bitmap = block ? block + header : nullptr;
    bool ok = block != nullptr && stream.init(false);
    if (ok) {
      stream.setSource(face.deflate, face.deflateBytes);
      ok = stream.read(bitmap, face.bytes) && uiFontPackHash(bitmap, face.bytes) == face.hash;
    }
    if (!ok) {
      LOG_ERR("MAIN", "UI font %s could not be inflated", face.name);
      failed[i] = true;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
      heap_caps_free(block);
#else
      std::free(block);
#endif
      continue;
    }
    auto* data = new (block) EpdFontData(*face.font->data);
    data->bitmap = bitmap;
    face.font->data = data;
    total += header + face.bytes;
    if (!working) working = data;
  }
  for (size_t i = 0; i < std::size(uiFontPackFaces); ++i)
    if (failed[i] && working) uiFontPackFaces[i].font->data = working;
  LOG_INF("MAIN", "UI fonts inflated: %u bytes in %lu ms", static_cast<unsigned>(total), millis() - started);
}

void insertUiFonts(GfxRenderer& renderer) {
  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);
  renderer.insertFont(DISPLAY_FONT_ID, displayFontFamily);
  renderer.insertFont(TITLE_FONT_ID, titleFontFamily);
  renderer.insertFont(SERIF_FONT_ID, serifFontFamily);
#if ORBITINK_UI_DENSITY_HIGH
  renderer.insertFont(BOOK_TITLE_FONT_ID, bookTitleFontFamily);
#endif
  renderer.insertFont(SERIF_DIGITS_FONT_ID, serifDigitsFontFamily);
}
