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
#if CROSSINK_APP_CAP_TOUCH
  if (!gpio.hasTouch() && rowType == UiListRowType::SingleLine) props.labelText.maxLines = 1;
#else
  if (rowType == UiListRowType::SingleLine) props.labelText.maxLines = 1;
#endif
  if (props.rowHeight <= 0) props.rowHeight = uiListRowHeight(tokens, rowType);
  // Subtitle rows may wrap their labels, so retain FreeInkUI's font-derived
  // two-line height and avoid overlapping the following item.
  if (props.labelText.maxLines > 1) props.rowHeight = std::max(props.rowHeight, tokens.rowHeight);
  if (props.rowGap < 0) props.rowGap = tokens.listRowGap;
  if (OrbitInkUi::chromeApplies() && !props.toggleCheckbox) {
    // OrbitInk switch (0.1.0-beta.1 field report: Settings still showed CrossInk's square
    // switch): a fully rounded track with a round knob, inked when on.
    using namespace OrbitInkTokens;
    props.toggleWidth = static_cast<int16_t>(r3(44));
    props.toggleHeight = static_cast<int16_t>(r3(24));
    props.toggleRadius = static_cast<uint8_t>(r3(12));
    props.toggleKnobInset = static_cast<int16_t>(r3(4));
    props.toggleKnobRadius = static_cast<uint8_t>(r3(8));
    props.toggleBorderWidth = 2;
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
    // OrbitInk rows (R3 07-settings): bold labels on the 24 px margins, a rule between rows,
    // and touch rows of at least 64 reference px.
    using namespace OrbitInkTokens;
    tokens.listSeparator = fui::Paint::solid(fui::Color::Black);
    tokens.listInset = static_cast<int16_t>(kMargin - r3(8));
    tokens.listSidePadding = static_cast<int16_t>(r3(8));
    tokens.listTouchMinRowHeight = static_cast<int16_t>(r3(64));
    tokens.listRowRadius = 0;
    tokens.bodyText.bold = true;
    tokens.headerUnderline = 0;
    // One focus style (R3): the rounded 2 px outline of the Settings root and the Menu,
    // not a grey band, on every sub-page list. InvertFill keeps FreeInkUI from re-filling it.
    tokens.listRow = fui::defaultListRowStyles();
    fui::BoxStyle outline = tokens.listRow.normal;
    outline.border = fui::Paint::solid(fui::Color::Black);
    outline.borderWidth = static_cast<uint8_t>(kRule);
    outline.radius = static_cast<uint8_t>(kButtonRadius);
    tokens.listRow.selected = outline;
    tokens.listRow.active = outline;
    tokens.listSelectionStyle = fui::SelectionStyle::InvertFill;
    // Disabled rows (R3-D): a gray foreground, which GfxRenderer::drawTextDither draws as
    // a regular-weight label among the bold ones (a dither pattern made glyphs unreadable).
    // A solid gray: textStyleWithForeground() carries only solid paints into the label.
    tokens.listRow.disabled.foreground = fui::Paint::solid(fui::Color::DarkGray);
  }
  return tokens;
}

// OrbitInk rows show the chevron icon where CrossInk wrote a ">" value: a row that opens a
// sub-page. Call on each built item; other values are left alone.
inline void uiNavigationCaret(freeink::ui::ListItem& item) {
  if (!OrbitInkUi::chromeApplies() || item.value == nullptr || item.value[0] != '>' || item.value[1] != '\0') return;
  static const freeink::ui::BitmapRef chevron = freeink::ui::bitmapFromIcon(ORBITINK_SMALL_ICON(chevron_right));
  item.value = nullptr;
  item.valueIcon = &chevron;
}
