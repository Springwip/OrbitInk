#pragma once

#include <EpdFontFamily.h>
#include <Icon.h>

#include <cstddef>
#include <cstdint>

#include "components/themes/BaseTheme.h"

class GfxRenderer;

// The R3 drawing primitives every OrbitInk screen shares (components.md): the status band,
// rules, outlined cards, progress tracks, buttons, the screen heading and the empty state.
// Monochrome only: R3's greys become black for text and lines, a dither for surfaces.
namespace OrbitInkUi {
enum class Align : uint8_t { Start, Center, End };

// One line of text in `box`, its baseline at `baseline`, ellipsized to the box's width.
void drawText(const GfxRenderer& renderer, int fontId, const Rect& box, int baseline, const char* text,
              Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR, bool black = true);
// The same with the baseline where R3 puts it for a box of that height (about 0.69 of it).
void drawTextInBox(const GfxRenderer& renderer, int fontId, const Rect& box, const char* text,
                   Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR, bool black = true);
// Up to `maxLines` lines wrapped to the box's width, the last one ellipsized; returns how
// many lines it drew. `lineStep` is the distance between baselines.
int drawWrapped(const GfxRenderer& renderer, int fontId, const Rect& box, int firstBaseline, int lineStep,
                const char* text, int maxLines, Align align = Align::Start,
                EpdFontFamily::Style style = EpdFontFamily::REGULAR, bool black = true);

// One line in capitals, letter-spaced by `tracking` px (the book-first Home's author line):
// ASCII and Latin-1 letters are raised, anything else is drawn as it is. Ellipsized to the box.
// Returns the width drawn.
int drawCaps(const GfxRenderer& renderer, int fontId, const Rect& box, int baseline, const char* text, int tracking,
             Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR);
// A text link followed by the small arrow, both in `box` at `baseline`; returns its width.
int drawArrowLink(const GfxRenderer& renderer, int fontId, const Rect& box, int baseline, const char* text,
                  Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR);
int arrowLinkWidth(const GfxRenderer& renderer, int fontId, const char* text,
                   EpdFontFamily::Style style = EpdFontFamily::REGULAR);

// A 2 px divider (R3's #B8B8B8, in black).
void drawRule(const GfxRenderer& renderer, int x, int y, int width);
// An outlined card: 2 px, 8 px radius, no fill.
void drawCard(const GfxRenderer& renderer, const Rect& rect, bool selected = false);
// A progress track, 7 reference px tall: on a light surface a dithered track with a black
// fill; on the dark resume card a dark grey track with a white fill.
void drawProgress(const GfxRenderer& renderer, const Rect& track, int permille, bool onDark = false);
// Primary (filled ink) or secondary (outlined) button, 5 px radius, label centred.
void drawButton(const GfxRenderer& renderer, const Rect& rect, const char* label, bool primary, bool selected = false);
// The outline of an action this reader or this book cannot take (R3 "disable"): dotted, so it
// reads as unavailable without a grey. The caller draws the label or icon inside.
void drawDottedOutline(const GfxRenderer& renderer, const Rect& rect);

// The status band (y 0-46): the clock, then charging, Wi-Fi, the exact percentage and the
// three-segment battery at the right, the rule at y 44.
void drawStatusBand(const GfxRenderer& renderer);
// True when screens wear the OrbitInk chrome (status band, headings, rows): the OrbitInk
// (BookOrbit) theme on a touch reader.
bool chromeApplies();
// The battery glyph alone, drawn to the R3 geometry at `size` px (26 A4, 32 Metalio):
// `percent` 0-100 picks 0-3 segments; above 100 means unknown (an empty shell and a dash).
void drawBattery(const GfxRenderer& renderer, int x, int y, int size, int percent, bool black = true);
// 0 empty, 1-33 low, 34-66 medium, 67-100 full (assets/icons/battery.md).
int batterySegments(int percent);

// R3 metric card (01-home week and streak, 246 x 120): the outline, the 26 px icon and the
// label on one line, the value in the display font under them (the body font when the value
// has a character the display font lacks or is too wide). Native offsets follow the card.
void drawMetricCard(const GfxRenderer& renderer, const Rect& card, const freeink::Icon& icon, const char* label,
                    const char* value, bool selected = false);
// The font a big value is set in: `preferred` (a Latin-only R3 font) when it carries every
// character and the text fits `width`, else UI_12 bold.
int valueFont(const GfxRenderer& renderer, int preferred, const char* text, int width);
// R3 durations: "45 min", "5 h 28", "3 h", "0 h".
void formatDuration(uint32_t minutes, char* out, size_t size);

// The screen heading under the status band: the title (40 px Inter Bold) from y 52, the
// subtitle from y 106, and an optional 26 px action icon in the 76 x 76 box at (452, 48).
void drawHeading(const GfxRenderer& renderer, const char* title, const char* subtitle,
                 const freeink::Icon* action = nullptr);
Rect headingActionRect(const GfxRenderer& renderer);

// An empty or error state: illustration, heading, explanation and an optional primary action.
// Returns the action's rectangle (empty when there is none).
Rect drawEmptyState(const GfxRenderer& renderer, int top, const freeink::Icon& icon, const char* heading,
                    const char* explanation, const char* action);

// The R3 brand screen (13-system): the official mark in its 184 px square (228 on the
// Metalio), the ORBITINK wordmark, the tagline and, when given, the boot state near the
// bottom. Boot and the default sleep screen use it with the BookOrbit theme on touch.
// `detail`, when given, explains the state (13-system error: what failed and what to do),
// centred between the tagline and the state line.
void drawBrandScreen(const GfxRenderer& renderer, const char* state, const char* detail = nullptr);
// Whether boot and sleep follow R3: the BookOrbit theme on a touch reader, like the screens.
bool brandScreenApplies(bool hasTouch);
}  // namespace OrbitInkUi
