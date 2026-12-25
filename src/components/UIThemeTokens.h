#pragma once
#ifndef SIMULATOR
#include <BoardConfig.h>
#endif
#include <FreeInkUIGfxRenderer.h>
#include <FreeInkUIIcon.h>
#include <HalGPIO.h>
#include <HalTiltSensor.h>

#include <algorithm>
#include <cctype>
#include <string>

#include "AppCapabilities.h"
#include "CrossPointSettings.h"
#include "UITheme.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"

namespace UiThemeTokensDetail {
inline int16_t scaledListMetric(const int metric) {
  constexpr int baseFontSize = 10;
  int scaleFontSize = baseFontSize;
  switch (SETTINGS.uiScale) {
    case CrossPointSettings::UI_SCALE_LARGE:
      scaleFontSize = 12;
      break;
    case CrossPointSettings::UI_SCALE_SMALL:
    default:
      break;
  }
  return static_cast<int16_t>((metric * scaleFontSize + baseFontSize / 2) / baseFontSize);
}
}  // namespace UiThemeTokensDetail

enum class UiListRowType : uint8_t {
  SingleLine,
  WithSubtitle,
};

inline int16_t uiListRowHeight(const freeink::ui::ThemeTokens& tokens, const UiListRowType rowType) {
  if (gpio.hasTouch()) return tokens.rowHeight;

  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();
  switch (rowType) {
    case UiListRowType::SingleLine:
      return UiThemeTokensDetail::scaledListMetric(metrics.listRowHeight);
    case UiListRowType::WithSubtitle:
      return UiThemeTokensDetail::scaledListMetric(metrics.listWithSubtitleRowHeight);
  }
  return tokens.rowHeight;
}

inline uint16_t configureUiList(freeink::ui::ListProps& props, const freeink::ui::ThemeTokens& tokens,
                                const freeink::ui::Rect rect, const UiListRowType rowType = UiListRowType::SingleLine) {
  // Button-only menus used compact, single-line rows before their FreeInkUI
  // migration. Keep that layout unless the caller explicitly needs a subtitle.
  if (!gpio.hasTouch() && rowType == UiListRowType::SingleLine) props.labelText.maxLines = 1;
  if (props.rowHeight <= 0) props.rowHeight = uiListRowHeight(tokens, rowType);
  // Subtitle rows may wrap their labels, so retain FreeInkUI's font-derived
  // two-line height and avoid overlapping the following item.
  if (props.labelText.maxLines > 1) props.rowHeight = std::max(props.rowHeight, tokens.rowHeight);
  if (props.rowGap < 0) props.rowGap = tokens.listRowGap;
  if (OrbitInkUi::chromeApplies() && gpio.hasTouch()) {
    // rows are bands of the menu pages' height, closed by a 1 px rule, no gap between them.
    props.rowHeight = std::max<int16_t>(props.rowHeight, static_cast<int16_t>(OrbitInkTokens::kRow));
    props.rowGap = 0;
  }
  if (OrbitInkUi::chromeApplies()) {
    // The icon, the label and the trailing slot stand where MenuPage::drawRow() puts them.
    props.textGap = static_cast<int16_t>(OrbitInkTokens::kRowIconGap);
    props.valueInset = 0;
  }
  if (OrbitInkUi::chromeApplies() && !props.toggleCheckbox) {
    // OrbitInk switch (components.md): a 44 x 24 track with a 1 px black frame and a filled
    // round knob, inked when on.
    using namespace OrbitInkTokens;
    props.toggleWidth = static_cast<int16_t>(r3(44));
    props.toggleHeight = static_cast<int16_t>(r3(24));
    props.toggleRadius = static_cast<uint8_t>(r3(12));
    props.toggleKnobInset = static_cast<int16_t>(r3(4));
    props.toggleKnobRadius = static_cast<uint8_t>(r3(8));
    props.toggleBorderWidth = static_cast<uint8_t>(kFrame);
  }
  return freeink::ui::listVisibleRows(rect, props.rowHeight, props.rowGap);
}

// Merges the active UITheme's shape with uiScale-derived sizes. Touch builds
// retain FreeInkUI's larger font-derived rows; button devices use the theme's
// compact one-line/two-line metrics, scaled with the selected UI font size.
inline freeink::ui::ThemeTokens uiThemeTokens(const freeink::ui::GfxRendererTarget& target) {
  namespace fui = freeink::ui;
  const ThemeMetrics& metrics = UITheme::getInstance().getMetrics();

  fui::ThemeTokens tokens = fui::themeTokensForLineHeight(target.lineHeight(fui::GfxRendererTarget::FONT_BODY));
  tokens.listRowGap = static_cast<int16_t>(metrics.listRowGap);
  tokens.listRowRadius = static_cast<uint8_t>(metrics.listRowRadius);
  tokens.listInset = static_cast<int16_t>(metrics.listInset);
  tokens.listSidePadding = static_cast<int16_t>(metrics.listSidePadding);
  tokens.listSelectionStyle = static_cast<fui::SelectionStyle>(metrics.listSelectionStyle);
  tokens.listScrollWidth = static_cast<int16_t>(metrics.listScrollWidth);
  tokens.listScrollSide = static_cast<uint8_t>(metrics.listScrollSide);
  tokens.headerSidePadding = static_cast<int16_t>(metrics.headerSidePadding);
  tokens.headerUnderline = static_cast<uint8_t>(metrics.headerUnderlineSize);
  tokens.headerTitleAlign = static_cast<fui::TextAlign>(metrics.headerTitleAlign);
  tokens.bodyText.bold = metrics.listTitleBold;
  if (OrbitInkUi::chromeApplies()) {
    // OrbitInk rows (beta.4 design system, settings-subpage template): body-role labels
    // (Inter Regular) on the 24 px margins, a 1 px black rule between rows, 76 px targets.
    using namespace OrbitInkTokens;
    // Solid black without the grey tones (GfxRenderer::fillRectDither()).
    tokens.listSeparator = fui::Paint::dither(fui::Color::LightGray);
    // Rows and their rules start on the 24 px margin of the screen, whatever the viewable
    // inset (A4 rounded corners) that the content rect already starts at.
    extern GfxRenderer renderer;
    int insetTop = 0, insetRight = 0, insetBottom = 0, insetLeft = 0;
    renderer.getOrientedViewableTRBL(&insetTop, &insetRight, &insetBottom, &insetLeft);
    tokens.listSidePadding = 0;
    tokens.listInset = static_cast<int16_t>(std::max(0, kMargin - insetLeft));
    tokens.listTouchMinRowHeight = static_cast<int16_t>(kRow);
    tokens.listRowRadius = 0;
    tokens.bodyText.bold = false;
    tokens.headerUnderline = 0;
    // One focus style, as OrbitInkUi::drawFocus: a light grey band, black text on it.
    tokens.listRow = fui::defaultListRowStyles();
    fui::BoxStyle band = tokens.listRow.normal;
    band.radius = 0;
    tokens.listRow.selected = band;
    tokens.listRow.active = band;
    tokens.listSelectionStyle = fui::SelectionStyle::LightPill;
    // Disabled rows (R3-D): GfxRenderer::drawTextDither draws this as a regular-weight
    // label. Open finding UI-DIS: the beta.4 contract asks for an outline and a reason
    // instead of any grey; kept until that state is redrawn.
    tokens.listRow.disabled.foreground = fui::Paint::solid(fui::Color::DarkGray);
  }
  return tokens;
}

// OrbitInk rows show the chevron icon where OrbitInk wrote a ">" value: a row that opens a
// sub-page. Call on each built item; other values are left alone.
inline void uiNavigationCaret(freeink::ui::ListItem& item) {
  if (!OrbitInkUi::chromeApplies() || item.value == nullptr || item.value[0] != '>' || item.value[1] != '\0') return;
  static const freeink::ui::BitmapRef chevron = freeink::ui::bitmapFromIcon(ORBITINK_SMALL_ICON(chevron_right));
  item.value = nullptr;
  item.valueIcon = &chevron;
}
