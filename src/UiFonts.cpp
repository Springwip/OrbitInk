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
#include <vector>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_heap_caps.h>
#endif

#include "FilenameFontSystem.h"
#include "fontIds.h"
#if ORBITINK_UI_DENSITY_HIGH
#include <HalScalableFont.h>
#include <InterfaceAssets.generated.h>
#include <Memory.h>
#endif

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
  data.exactSteps = true;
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
// The Metalio E-Ink 4 Plus draws its interface from outlines, in the exact pixels, weights and
// letter-spacing of its design (interface(), below). One bitmap face stays for the cases where
// they cannot be opened: menus stay readable.
UI_FONT_PACK_DATA(instrument_13_regular)
EpdFont emergencyFont(&instrument_13_regularPacked);
EpdFontFamily emergencyFontFamily(&emergencyFont, &emergencyFont);
const EpdFont uiSymbols10Font(&ui_symbols_14);

const UiFontPackFace uiFontPackFaces[] = {UI_FONT_PACK_FACE(emergencyFont, instrument_13_regular)};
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

constexpr EpdFontData interfaceFace(EpdFontData data) {
  data.exactSteps = true;
  return data;
}
constexpr EpdFontData displayFace = interfaceFace(display_19_bold);
constexpr EpdFontData titleFace = interfaceFace(title_14_bold);
constexpr EpdFontData serifFace = interfaceFace(serif_19_bold);
EpdFont displayFont(&displayFace);
EpdFont titleFont(&titleFace);
EpdFont serifFont(&serifFace);
EpdFont serifDigitsFont(&serif_digits_80);
EpdFont captionFont(&caption_5_bold);
EpdFont& serifDigitsBoldFont = serifDigitsFont;

const UiFontPackFace uiFontPackFaces[] = {
    UI_FONT_PACK_FACE(smallFont, inter_8_regular),        UI_FONT_PACK_FACE(smallBoldFont, inter_8_bold),
    UI_FONT_PACK_FACE(ui10RegularFont, inter_10_regular), UI_FONT_PACK_FACE(ui10BoldFont, inter_10_bold),
    UI_FONT_PACK_FACE(ui12RegularFont, inter_12_regular), UI_FONT_PACK_FACE(ui12BoldFont, inter_12_bold)};
// Design-system roles (docs/interface-concept/design-system.md): DISPLAY is the number role
// (Inter Bold, tabular figures), TITLE the book-title role (ChareInk7 Bold); both Latin only,
// the same face for both styles.
EpdFontFamily displayFontFamily(&displayFont, &displayFont);
EpdFontFamily titleFontFamily(&titleFont, &titleFont);
// SERIF is the heading role (ChareInk7 Bold, OFL). Each face fills every style.
EpdFontFamily serifFontFamily(&serifFont, &serifFont);
EpdFontFamily serifDigitsFontFamily(&serifDigitsFont, &serifDigitsBoldFont);
EpdFontFamily captionFontFamily(&captionFont, &captionFont);
#endif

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

#if ORBITINK_UI_DENSITY_HIGH
namespace {
struct Outlines {
  const uint8_t* deflate;
  size_t deflateBytes;
  size_t bytes;
  uint32_t hash;
};
#define INTERFACE_OUTLINES(name)                                                                                  \
  Outlines {                                                                                                      \
    interface_##name##Deflate, sizeof(interface_##name##Deflate), interface_##name##Bytes, interface_##name##Hash \
  }
constexpr Outlines outlines[] = {INTERFACE_OUTLINES(newsreader_title), INTERFACE_OUTLINES(newsreader_text),
                                 INTERFACE_OUTLINES(instrument), INTERFACE_OUTLINES(inter_regular),
                                 INTERFACE_OUTLINES(inter_bold)};
enum : uint8_t { kNewsreaderTitle, kNewsreaderText, kInstrument, kInterRegular, kInterBold };
HeapByteBuffer outlineBytes[std::size(outlines)];

// Each face opens on its first use: a weight costs its own copy of the variation data.
struct InterfaceFace {
  uint8_t outlines;
  uint16_t weight;
};
constexpr InterfaceFace interfaceFaces[] = {
    {kNewsreaderText, 455},  {kNewsreaderTitle, 660}, {kNewsreaderTitle, 670}, {kNewsreaderTitle, 690},
    {kNewsreaderTitle, 700}, {kInstrument, 500},      {kInstrument, 530},      {kInstrument, 600},
    {kInstrument, 650},      {kInstrument, 700},      {kInterBold, 700},
};
static_assert(std::size(interfaceFaces) == static_cast<size_t>(UiFace::Count));
enum class FaceState : uint8_t { Closed, Open, Failed };
struct LoadedFace {
  HalScalableFont font;
  FaceState state = FaceState::Closed;
};
LoadedFace faces[std::size(interfaceFaces)];
LoadedFace backups[2];  // Inter regular and bold
GfxRenderer* fontRenderer = nullptr;

const uint8_t* inflateOutlines(const uint8_t index) {
  if (outlineBytes[index]) return outlineBytes[index].get();
  const Outlines& source = outlines[index];
  HeapByteBuffer bytes =
      psramHeapAvailable() ? makePsramByteBufferNoThrow(source.bytes) : makeHeapByteBufferNoThrow(source.bytes);
  InflateStream stream;
  if (!bytes || !stream.init(false)) {
    LOG_ERR("MAIN", "No memory for interface outlines %u", static_cast<unsigned>(index));
    return nullptr;
  }
  stream.setSource(source.deflate, source.deflateBytes);
  if (!stream.read(bytes.get(), source.bytes) || uiFontPackHash(bytes.get(), source.bytes) != source.hash) {
    LOG_ERR("MAIN", "Interface outlines %u damaged", static_cast<unsigned>(index));
    return nullptr;
  }
  outlineBytes[index] = std::move(bytes);
  return outlineBytes[index].get();
}

HalScalableFont* open(LoadedFace& face, const uint8_t source, const int weight, HalScalableFont* backup) {
  if (face.state == FaceState::Closed) {
    const uint8_t* bytes = inflateOutlines(source);
    const bool ok = bytes && face.font.openInterface(bytes, outlines[source].bytes, weight, backup);
    face.state = ok ? FaceState::Open : FaceState::Failed;
  }
  return face.state == FaceState::Open ? &face.font : nullptr;
}

const EpdFont* interfaceFont(const UiFace name, const int pixels, const int tracking16, const bool tabular) {
  const auto index = static_cast<size_t>(name);
  const InterfaceFace& face = interfaceFaces[index];
  const bool bold = face.weight >= 600;
  // Static faces: their own weight, 400, whichever style they are.
  HalScalableFont* backup = open(backups[bold], bold ? kInterBold : kInterRegular, 400, nullptr);
  // Static outlines are already at their weight.
  HalScalableFont* font = open(faces[index], face.outlines, face.outlines == kInterBold ? 400 : face.weight, backup);
  if (!font) return nullptr;
  return font->atPixels({static_cast<uint8_t>(pixels), static_cast<int8_t>(tracking16), tabular});
}

constexpr int kUiFontIds = 0x55000000;

// Letter-spacing in sixteenths of a pixel, from thousandths of an em.
int trackingSixteenths(const int pixels, const int thousandths) {
  return (pixels * thousandths * 16 + (thousandths < 0 ? -500 : 500)) / 1000;
}

// The fixed roles, for the screens that ask for a size rather than a style.
void insertRole(GfxRenderer& renderer, const int id, const UiFace regular, const UiFace bold, const int pixels,
                const EpdFont* symbols = nullptr, const int trackingThousandths = 0) {
  const int tracking16 = trackingSixteenths(pixels, trackingThousandths);
  const EpdFont* regularFont = interfaceFont(regular, pixels, tracking16, false);
  const EpdFont* boldFont = interfaceFont(bold, pixels, tracking16, false);
  renderer.insertFont(id, regularFont && boldFont ? EpdFontFamily(regularFont, boldFont, nullptr, nullptr, symbols)
                                                  : emergencyFontFamily);
}
}  // namespace

int uiFont(const UiFace face, const int pixels, const int trackingThousandths, const bool tabular) {
  const int tracking16 = trackingSixteenths(pixels, trackingThousandths);
  const int id =
      kUiFontIds | static_cast<int>(face) << 20 | (tabular ? 1 << 19 : 0) | pixels << 8 | (tracking16 & 0xFF);
  if (!fontRenderer) return UI_10_FONT_ID;
  ScalableFontAccess access;
  if (fontRenderer->getFontMap().count(id) == 0) {
    const EpdFont* font = interfaceFont(face, pixels, tracking16, tabular);
    fontRenderer->insertFont(
        id, font ? EpdFontFamily(font, font, nullptr, nullptr, &uiSymbols10Font) : emergencyFontFamily);
    filenameFontSystem.extendInterfaceFont(*fontRenderer, id, pixels);
  }
  return id;
}

void forEachUiFont(const std::function<void(int id, int pixels)>& visit) {
  if (!fontRenderer) return;
  std::vector<int> ids;  // a visit may register fonts of its own
  for (const auto& font : fontRenderer->getFontMap())
    if ((font.first & 0x7F000000) == kUiFontIds) ids.push_back(font.first);
  for (const int id : ids) visit(id, id >> 8 & 0x7FF);
}

void insertUiFonts(GfxRenderer& renderer) {
  fontRenderer = &renderer;
  insertRole(renderer, SMALL_FONT_ID, UiFace::Sans530, UiFace::Sans700, 23);
  insertRole(renderer, UI_10_FONT_ID, UiFace::Sans500, UiFace::Sans700, 26, &uiSymbols10Font);
  insertRole(renderer, UI_12_FONT_ID, UiFace::Sans530, UiFace::Sans600, 30, &uiSymbols10Font);
  insertRole(renderer, DISPLAY_FONT_ID, UiFace::Title660, UiFace::Title660, 50, nullptr, -24);
  insertRole(renderer, TITLE_FONT_ID, UiFace::Title700, UiFace::Title700, 37, nullptr, -20);
  insertRole(renderer, SERIF_FONT_ID, UiFace::Title660, UiFace::Title660, 55, nullptr, -28);
  insertRole(renderer, BOOK_TITLE_FONT_ID, UiFace::Text455, UiFace::Title700, 29, nullptr, -20);
  insertRole(renderer, SERIF_DIGITS_FONT_ID, UiFace::Title660, UiFace::Title660, 91);
}
#else
void insertUiFonts(GfxRenderer& renderer) {
  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);
  renderer.insertFont(DISPLAY_FONT_ID, displayFontFamily);
  renderer.insertFont(TITLE_FONT_ID, titleFontFamily);
  renderer.insertFont(SERIF_FONT_ID, serifFontFamily);
  renderer.insertFont(SERIF_DIGITS_FONT_ID, serifDigitsFontFamily);
  renderer.insertFont(CAPTION_FONT_ID, captionFontFamily);
}
#endif
