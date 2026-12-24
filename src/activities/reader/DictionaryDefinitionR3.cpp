// R3 06-dictionary for DictionaryDefinitionActivity: the full-screen entry the BookOrbit
// theme shows on a touch reader (design/orbitink-interface @ e08d8d7, 06-dictionary.json).
// Reference coordinates are the A4's pixels; r3() scales them to the Metalio, and rows tied
// to the bottom edge (the two buttons) keep their distance from it.
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "DictionaryDefinitionActivity.h"
#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// The source structure is the dictionary's own: R3's part-of-speech and example rows would
// be invented data, so the rule and the DEFINITION label move up under the headword.
constexpr int kSourceTop = 132;
constexpr int kSourceBaseline = 155;
constexpr int kHeadwordBaseline = 231;
constexpr int kRuleTop = 262;
constexpr int kLabelTop = 277;
constexpr int kLabelBaseline = 302;
constexpr int kBodyTop = 326;
constexpr int kButtonsTop = 668;  // from the bottom edge: 100 reference px above it
constexpr int kButtonGap = 16;    // between the last definition line and the buttons

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}
}  // namespace

bool DictionaryDefinitionActivity::r3LayoutApplies() const {
  return !hasModalBackground() && mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

int DictionaryDefinitionActivity::r3BodyTop() const { return r3(kBodyTop); }

int DictionaryDefinitionActivity::r3BodyBottom() const { return r3HistoryRect().y - r3(kButtonGap); }

int DictionaryDefinitionActivity::r3HeadwordBaseline() const { return r3(kHeadwordBaseline); }

Rect DictionaryDefinitionActivity::r3BackRect() const { return Rect{kMargin, r3(48), r3Span(24, 76), r3Span(48, 76)}; }

Rect DictionaryDefinitionActivity::r3HistoryRect() const {
  const int top = renderer.getScreenHeight() - (r3(768) - r3(kButtonsTop));
  return Rect{kMargin, top, (renderer.getScreenWidth() - 2 * kMargin - kGap) / 2, r3Span(kButtonsTop, 76)};
}

Rect DictionaryDefinitionActivity::r3SourceRect() const {
  const Rect history = r3HistoryRect();
  return Rect{history.x + history.width + kGap, history.y, history.width, history.height};
}

Rect DictionaryDefinitionActivity::r3ClippingRect() const {
  return Rect{kHeaderActionX, kHeaderActionY, kAction, kAction};
}

void DictionaryDefinitionActivity::drawR3Chrome() const {
  const int screenWidth = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);

  // Header: back arrow (43, 72) and title (104, 52). A lookup that can become a clipping
  // keeps that action as the heading's right-hand icon.
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  const int titleRight = hasClippingRequest_ ? kHeaderActionX : screenWidth - kMargin;
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{r3x(104), kTitleTop, titleRight - r3x(104), kTitleHeight},
                       kTitleBaseline, tr(STR_DICTIONARY), Align::Start, EpdFontFamily::BOLD);
  if (hasClippingRequest_) {
    const Rect clip = r3ClippingRect();
    drawLucideIcon(renderer, ORBITINK_ICON(highlight), clip.x + (clip.width - kIcon) / 2,
                   clip.y + (clip.height - kIcon) / 2);
  }

  // Source line: the dictionary's name, and the page when the entry has more than one.
  char pageInfo[16] = {};
  if (!isWordSelectMode && totalPages > 1) snprintf(pageInfo, sizeof(pageInfo), "%d/%d", currentPage + 1, totalPages);
  const int pageWidth = pageInfo[0] ? renderer.getTextWidth(UI_10_FONT_ID, pageInfo, EpdFontFamily::BOLD) : 0;
  const Rect source{kMargin, r3(kSourceTop), screenWidth - 2 * kMargin, r3Span(kSourceTop, 35)};
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID,
                       Rect{source.x, source.y, source.width - (pageWidth > 0 ? pageWidth + kGap : 0), source.height},
                       r3(kSourceBaseline), dictionaryName_.c_str(), Align::Start, EpdFontFamily::BOLD);
  if (pageInfo[0]) {
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, source, r3(kSourceBaseline), pageInfo, Align::End,
                         EpdFontFamily::BOLD);
  }

  OrbitInkUi::drawRule(renderer, kMargin, r3(kRuleTop), screenWidth - 2 * kMargin);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID,
                       Rect{kMargin, r3(kLabelTop), screenWidth - 2 * kMargin, r3Span(kLabelTop, 39)},
                       r3(kLabelBaseline), tr(STR_DICT_R3_DEFINITION), Align::Start, EpdFontFamily::BOLD);

  // History (24, 668) and Change source (282, 668), 246 x 76: outlined, or dotted when this
  // lookup cannot take them (no book history, or a picker-less definition).
  const Rect history = r3HistoryRect();
  const Rect sourceButton = r3SourceRect();
  const auto button = [this](const Rect& rect, const char* label, const bool available) {
    if (available) {
      OrbitInkUi::drawButton(renderer, rect, label, false);
    } else {
      OrbitInkUi::drawDottedOutline(renderer, rect);
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{rect.x + r3(8), rect.y, rect.width - 2 * r3(8), rect.height},
                           rect.y + (rect.height + renderer.getFontAscenderSize(UI_12_FONT_ID) * 7 / 10) / 2, label,
                           Align::Center, EpdFontFamily::BOLD);
    }
  };
  button(history, tr(STR_DICT_R3_HISTORY), r3HistoryAvailable());
  button(sourceButton, tr(STR_DICT_R3_CHANGE_SOURCE), showLookupButton);
}

bool DictionaryDefinitionActivity::handleR3Tap() {
  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return false;
  if (hasClippingRequest_ && inside(r3ClippingRect(), x, y)) {
    setResult(ActivityResult{clippingRequest_});
    finish();
    return true;
  }
  if (inside(r3HistoryRect(), x, y)) {
    if (r3HistoryAvailable()) {
      setResult(ActivityResult{DictionaryHistoryRequest{}});
      finish();
    }
    return true;
  }
  if (inside(r3SourceRect(), x, y)) {
    if (showLookupButton) openDictionarySwitch(foundLocation.folderPath);
    return true;
  }
  return false;
}
