#pragma once

#include <cstdint>
#include <functional>

class GfxRenderer;

// The firmware's built-in interface faces: Inter (small, UI 10, UI 12), the display and
// title roles, and the serif heading faces. Inter bitmaps ship deflated in flash.

// Inflates the Inter bitmaps once per run, before the first draw: PSRAM first, internal
// RAM as a last resort; a face that cannot be inflated borrows a working one.
void inflateUiFonts();
// Registers every interface face under its font ID.
void insertUiFonts(GfxRenderer& renderer);

#if ORBITINK_UI_DENSITY_HIGH
// The Metalio E-Ink 4 Plus style: Newsreader (titles at optical size 30, texts at 14) and
// Instrument Sans, by weight, with one Inter.
enum class UiFace : uint8_t {
  Text455,
  Title660,
  Title670,
  Title690,
  Title700,
  Sans500,
  Sans530,
  Sans600,
  Sans650,
  Sans700,
  Inter700,  // the state under a Library cover
  Count,
};
// The font ID of a face at an exact size in pixels, letter-spacing in thousandths of an em and,
// if asked, figures of equal width. Registered on its first use, and drawn the same in every style.
int uiFont(UiFace face, int pixels, int trackingThousandths = 0, bool tabular = false);
// Every ID uiFont() has registered so far, with its size.
void forEachUiFont(const std::function<void(int id, int pixels)>& visit);
#endif
