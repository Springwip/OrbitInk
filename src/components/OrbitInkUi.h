#pragma once

#include <EpdFontFamily.h>
#include <Icon.h>

#include <cstddef>
#include <cstdint>

#include "components/OrbitInkTokens.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;

// The R3 drawing primitives every OrbitInk screen shares (components.md): the status band,
// rules, outlined cards, progress tracks, buttons, the screen heading and the empty state.
// Drawn in black and white; the Metalio's greys are laid over them (OrbitInkTokens::kTone...).
namespace OrbitInkUi {
enum class Align : uint8_t { Start, Center, End };

// One line of text in `box`, its baseline at `baseline`, ellipsized to the box's width.
void drawText(const GfxRenderer& renderer, int fontId, const Rect& box, int baseline, const char* text,
              Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR, bool black = true);
// The same with the baseline where R3 puts it for a box of that height (about 0.69 of it).
void drawTextInBox(const GfxRenderer& renderer, int fontId, const Rect& box, const char* text,
                   Align align = Align::Start, EpdFontFamily::Style style = EpdFontFamily::REGULAR, bool black = true);
// The baseline that centres a line of `fontId` in the `height` px from `y`.
int middleBaseline(const GfxRenderer& renderer, int fontId, int y, int height);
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

// A separator: one native pixel, the same on every screen: black, grey on the Metalio.
void drawRule(const GfxRenderer& renderer, int x, int y, int width);
// Secondary text, already drawn in `box`: grey on the Metalio, black on the A4.
void toneQuiet(const GfxRenderer& renderer, const Rect& box);
// An outline already drawn around `rect`: grey on the Metalio, black on the A4.
void toneOutline(const GfxRenderer& renderer, const Rect& rect, int radius = 0);
// A grey surface that fades along `degrees` (90 to the right, 180 down) between two levels in
// sixteenths, the second reached at `endPercent` of the way. Nothing on the A4.
void fadeSurface(const GfxRenderer& renderer, const Rect& rect, int degrees, int from, int to, int endPercent = 100,
                 int radius = 0);
// An outlined box: 1 px, the button radius, no fill; focus adds the 2 px inset outline.
void drawCard(const GfxRenderer& renderer, const Rect& rect, bool selected = false);
// The focus mark (physical buttons): a 2 px outline inset 2 px in `rect`, white on a filled
// control (`onDark`). Distinct from selection (filled) and from the active destination.
void drawFocus(const GfxRenderer& renderer, const Rect& rect, bool onDark = false);
// A progress track: 1 px black outline, white inside, black fill for the known share
// (inverted with `onDark`); on the Metalio 4 px of grey, centred in `track`. Omit it when the
// progress is unknown.
void drawProgress(const GfxRenderer& renderer, const Rect& track, int permille, bool onDark = false);
// Primary (solid black, white label in bodyBold) or secondary (1 px outline, small bold label)
// button, 5/6 px radius; an optional icon, before the label or after it (`trailing`), is
// centred with it as one group.
void drawButton(const GfxRenderer& renderer, const Rect& rect, const char* label, bool primary, bool selected = false,
                const freeink::Icon* icon = nullptr, bool trailing = false);
// A full-width button of a page of its own (empty state, confirmation): the main and the quiet
// action keep the same label size.
void drawWideButton(const GfxRenderer& renderer, const Rect& button, const char* label, bool primary,
                    bool selected = false);
#if ORBITINK_UI_DENSITY_HIGH
// A button's label and icon alone, centred as one group, for a control that draws its own box.
void drawButtonFace(const GfxRenderer& renderer, const Rect& rect, const char* label, const freeink::Icon* icon,
                    bool trailing, bool black, int font);
#endif
// Text tabs across `bar`, the active one in bold over its marker, the rule under them all: the
// space the labels leave is shared between them or, when `packed`, they start at the left.
// tabRect() is one cell, for hit tests. `pixels` is the label's size on the Metalio, the font on
// the A4.
struct Tabs {
  Rect bar;
  const char* const* labels;
  int count;
  int active;
  int pixels;
  bool packed = false;
};
Rect tabRect(const GfxRenderer& renderer, const Tabs& tabs, int index);
void drawTabs(const GfxRenderer& renderer, const Tabs& tabs);
// The outline of an action this reader or this book cannot take (R3 "disable"): dotted, so it
// reads as unavailable without a grey. The caller draws the label or icon inside.
void drawDottedOutline(const GfxRenderer& renderer, const Rect& rect);

// The status band (y 0-46): the clock, then charging, Wi-Fi, the exact percentage and the
// battery gauge at the right, the rule at y 44.
void drawStatusBand(const GfxRenderer& renderer);
// True when screens wear the OrbitInk chrome (status band, headings, rows): the OrbitInk
// (BookOrbit) theme on a touch reader.
bool chromeApplies();
// The battery gauge alone (docs/interface-concept/icons/battery.md), filled to the exact
// level: `percent` 0-100, above 100 means unknown (an empty shell and a dash). In `glyph`, or
// centred in an icon box of `size` px.
void drawBattery(const GfxRenderer& renderer, const Rect& glyph, int percent, bool black = true);
void drawBattery(const GfxRenderer& renderer, int x, int y, int size, int percent, bool black = true);
// The charging bolt beside the gauge of the reader's status bar.
const freeink::Icon& readerChargingIcon();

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

// The book row (Home, In progress, Library list, series): 75 px from `top`, a 47 x 66 cover
// framed by a rule, the title in bodyBold, the author in the small role, the progress or
// status at the right, a 72 px square secondary action and the rule closing the row. The
// caller paints the cover into `cover` first.
struct BookRowRects {
  Rect cover;
  Rect action;  // the play / download button
  Rect detail;  // the rest of the row, which opens the book's detail
};
BookRowRects bookRowRects(const GfxRenderer& renderer, int top, int height = OrbitInkTokens::kBookRow);
// On the Metalio a long title and a long author take two lines each and make their row taller;
// `compact` is the title's smaller size in a list of downloads.
int bookRowHeight(const GfxRenderer& renderer, const char* title, const char* author, const char* state,
                  bool compact = false);
// beta4.json's `cover` role: a 1 px rule on the picture's own edge (`drawn`, see
// drawnBitmapRect()), never around the slot, so a cover narrower than its slot shows no
// white band inside its frame. A missing cover's placeholder takes the whole slot.
void drawCoverFrame(const GfxRenderer& renderer, const Rect& drawn, bool black = true);
void drawMissingCover(const GfxRenderer& renderer, const Rect& cover, bool onBlack = false);
// `state` is the percentage or a status word ("Finished"); without an `action` the row ends
// with a chevron: all of it opens.
void drawBookRow(const GfxRenderer& renderer, int top, int height, const char* title, const char* author,
                 const char* state, const freeink::Icon* action, bool selectedAction = false, bool compact = false);
// A section line at `baseline`: the label in the section-title role at the left, `pixels` high
// on the Metalio, and optionally a small bold link with its chevron at the right.
void drawSectionLine(const GfxRenderer& renderer, int baseline, const char* label, const char* link = nullptr,
                     int pixels = 37);

// The screen header (beta4.json): the heading role (ChareInk7 Bold 19/24 pt) in the box at
// y 52, 56 high; an optional back arrow at the left (its 76 x 76 box from (24, 44), the
// title then from x 104) and up to two actions at the right in 76 x 76 boxes.
void drawHeader(const GfxRenderer& renderer, const char* title, bool back, const freeink::Icon* action = nullptr,
                const freeink::Icon* secondAction = nullptr);
// The heading alone, `width` px from `left`, on the header's line: beside a back arrow (`back`)
// or at the margin.
// A title too long for the line takes a smaller size, on every page, and is cut only after that.
void drawTitle(const GfxRenderer& renderer, const char* title, int left, int width, bool back);
// The font the heading is set in for `title`: the serif when it carries every character.
int headingFont(const GfxRenderer& renderer, const char* title, int width);
// The font of a book's title in a list or under a cover: the 4 Plus's serif when it carries
// every character, else `fallback` with the file-name fallbacks.
int bookTitleFont(const GfxRenderer& renderer, const char* title, int fallback);
// The header without a back arrow; a subtitle (inherited screens only) in the small role.
void drawHeading(const GfxRenderer& renderer, const char* title, const char* subtitle,
                 const freeink::Icon* action = nullptr);
Rect headingActionRect(const GfxRenderer& renderer);        // rightmost action box
Rect headingSecondActionRect(const GfxRenderer& renderer);  // the action box left of it
Rect headingBackRect();
// The Metalio's scroll rail at the right edge: a grey track of `height` px from `top`, a black
// thumb `offset` px down it and an arrow towards the rows left to see.
void drawScrollRail(const GfxRenderer& renderer, int top, int height, int thumb, int offset);
// Where a header action's icon is drawn in its box: against the margin side.
void drawHeaderActionIcon(const GfxRenderer& renderer, const Rect& box, const freeink::Icon& icon);

// Where drawEmptyState() puts its primary button for a symbol at `top` and these texts (for hit
// tests).
Rect emptyStateButtonRect(const GfxRenderer& renderer, int top, const char* heading, const char* explanation);
// And its secondary one, under that primary button.
Rect emptyStateSecondaryRect(const Rect& primary);
// The common empty / offline / error template (beta4.json `empty`): symbol, title, at most
// four lines of explanation, a primary action and an optional secondary one, all from the left
// margin. Returns the
// primary action's rectangle (empty when there is none); `secondaryRect` gets the other.
Rect drawEmptyState(const GfxRenderer& renderer, int top, const freeink::Icon& icon, const char* heading,
                    const char* explanation, const char* action, const char* secondary = nullptr,
                    Rect* secondaryRect = nullptr);

// The R3 brand screen (13-system): the official mark in its 184 px square (228 on the
// Metalio), the ORBITINK wordmark, the tagline and, when given, the boot state near the
// bottom. Boot and the default sleep screen use it with the BookOrbit theme on touch.
// `detail`, when given, explains the state (13-system error: what failed and what to do),
// centred between the tagline and the state line.
void drawBrandScreen(const GfxRenderer& renderer, const char* state, const char* detail = nullptr);
// Whether boot and sleep follow R3: the BookOrbit theme on a touch reader, like the screens.
bool brandScreenApplies(bool hasTouch);
}  // namespace OrbitInkUi
