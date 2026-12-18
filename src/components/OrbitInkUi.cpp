#include "OrbitInkUi.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "CrossPointSettings.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "images/LogoR3.h"
#include "network/WifiUtils.h"
#include "util/BatteryLevel.h"

namespace OrbitInkUi {
using namespace OrbitInkTokens;

namespace {
int alignedX(const Rect& box, const int width, const Align align) {
  switch (align) {
    case Align::Center:
      return box.x + (box.width - width) / 2;
    case Align::End:
      return box.x + box.width - width;
    case Align::Start:
    default:
      return box.x;
  }
}
}  // namespace

void drawText(const GfxRenderer& renderer, const int fontId, const Rect& box, const int baseline, const char* text,
              const Align align, const EpdFontFamily::Style style, const bool black) {
  if (!text || !text[0] || box.width <= 0) return;
  int width = renderer.getTextWidth(fontId, text, style);
  std::string clipped;
  if (width > box.width) {
    clipped = renderer.truncatedText(fontId, text, box.width, style);
    text = clipped.c_str();
    width = renderer.getTextWidth(fontId, text, style);
  }
  renderer.drawText(fontId, alignedX(box, width, align), baseline - renderer.getFontAscenderSize(fontId), text, black,
                    style);
}

void drawTextInBox(const GfxRenderer& renderer, const int fontId, const Rect& box, const char* text, const Align align,
                   const EpdFontFamily::Style style, const bool black) {
  drawText(renderer, fontId, box, box.y + (box.height * 69 + 50) / 100, text, align, style, black);
}

int drawCaps(const GfxRenderer& renderer, const int fontId, const Rect& box, const int baseline, const char* text,
             const int tracking, const Align align, const EpdFontFamily::Style style) {
  if (!text || !text[0] || box.width <= 0) return 0;
  char caps[96];
  size_t out = 0;
  for (const char* in = text; *in && out + 3 < sizeof(caps);) {
    const auto c = static_cast<uint8_t>(*in);
    if (c >= 'a' && c <= 'z') {
      caps[out++] = static_cast<char>(c - 'a' + 'A');
      in++;
    } else if (c == 0xC3 && static_cast<uint8_t>(in[1]) >= 0xA0 && static_cast<uint8_t>(in[1]) <= 0xBE &&
               static_cast<uint8_t>(in[1]) != 0xB7) {
      // à-þ to À-Þ (not ÷): the same lead byte, the trail byte 0x20 lower.
      caps[out++] = static_cast<char>(c);
      caps[out++] = static_cast<char>(static_cast<uint8_t>(in[1]) - 0x20);
      in += 2;
    } else if (c == 0xC5 && static_cast<uint8_t>(in[1]) == 0x93) {  // œ to Œ
      caps[out++] = static_cast<char>(c);
      caps[out++] = static_cast<char>(0x92);
      in += 2;
    } else {
      caps[out++] = *in++;
    }
  }
  // Never end on half a character when the buffer ran out.
  while (out > 0 && (static_cast<uint8_t>(caps[out - 1]) & 0xC0) == 0xC0) out--;
  caps[out] = '\0';
  const auto spacing = static_cast<int8_t>(std::clamp(tracking, 0, 20));
  int width = renderer.getTextWidth(fontId, caps, style, BidiUtils::BidiBaseDir::AUTO, spacing);
  while (width > box.width && out > 0) {
    // Ellipsize: drop characters until the text and "…" fit.
    do {
      out--;
    } while (out > 0 && (static_cast<uint8_t>(caps[out]) & 0xC0) == 0x80);
    while (out > 0 && caps[out - 1] == ' ') out--;
    snprintf(caps + out, sizeof(caps) - out, "\xE2\x80\xA6");
    width = renderer.getTextWidth(fontId, caps, style, BidiUtils::BidiBaseDir::AUTO, spacing);
  }
  renderer.drawText(fontId, alignedX(box, width, align), baseline - renderer.getFontAscenderSize(fontId), caps, true,
                    style, BidiUtils::BidiBaseDir::AUTO, spacing);
  return width;
}

int arrowLinkWidth(const GfxRenderer& renderer, const int fontId, const char* text, const EpdFontFamily::Style style) {
  const freeink::Icon& arrow = ORBITINK_SMALL_ICON(arrow_right);
  return renderer.getTextWidth(fontId, text, style) + OrbitInkTokens::r3(8) + arrow.w;
}

int drawArrowLink(const GfxRenderer& renderer, const int fontId, const Rect& box, const int baseline, const char* text,
                  const Align align, const EpdFontFamily::Style style) {
  const freeink::Icon& arrow = ORBITINK_SMALL_ICON(arrow_right);
  const int textWidth = renderer.getTextWidth(fontId, text, style);
  const int width = std::min(box.width, textWidth + OrbitInkTokens::r3(8) + arrow.w);
  const int x = alignedX(box, width, align);
  drawText(renderer, fontId, Rect{x, box.y, width - OrbitInkTokens::r3(8) - arrow.w, box.height}, baseline, text,
           Align::Start, style);
  // The arrow sits on the text's x-height middle.
  const int middle = baseline - renderer.getFontAscenderSize(fontId) * 2 / 5;
  drawLucideIcon(renderer, arrow, x + width - arrow.w, middle - arrow.h / 2);
  return width;
}

int drawWrapped(const GfxRenderer& renderer, const int fontId, const Rect& box, const int firstBaseline,
                const int lineStep, const char* text, const int maxLines, const Align align,
                const EpdFontFamily::Style style, const bool black) {
  if (!text || !text[0] || maxLines <= 0) return 0;
  const auto lines = renderer.wrappedText(fontId, text, box.width, maxLines, style);
  int baseline = firstBaseline;
  for (const auto& line : lines) {
    drawText(renderer, fontId, box, baseline, line.c_str(), align, style, black);
    baseline += lineStep;
  }
  return static_cast<int>(lines.size());
}

void drawRule(const GfxRenderer& renderer, const int x, const int y, const int width) {
  renderer.fillRect(x, y, width, kRule);
}

void drawCard(const GfxRenderer& renderer, const Rect& rect, const bool selected) {
  // Focus (physical buttons) thickens the outline instead of inverting the card.
  renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, selected ? 2 * kFrame : kFrame, kCardRadius, true);
}

void drawProgress(const GfxRenderer& renderer, const Rect& track, const int permille, const bool onDark) {
  const int clamped = std::clamp(permille, 0, 1000);
  const int filled = (track.width * clamped + 500) / 1000;
  const int radius = std::min(2, track.height / 2);
  if (onDark) {
    // R3: #626262 track and a white fill on the #202020 card; the track reads as a
    // dark dithered band, the fill as solid white.
    renderer.fillRoundedRect(track.x, track.y, track.width, track.height, radius, Color::DarkGray);
    if (filled > 0) renderer.fillRoundedRect(track.x, track.y, filled, track.height, radius, Color::White);
    return;
  }
  renderer.fillRoundedRect(track.x, track.y, track.width, track.height, radius, Color::LightGray);
  if (filled > 0) renderer.fillRoundedRect(track.x, track.y, filled, track.height, radius, Color::Black);
}

void drawButton(const GfxRenderer& renderer, const Rect& rect, const char* label, const bool primary,
                const bool selected) {
  if (primary) {
    renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, kButtonRadius, Color::Black);
    if (selected) {
      renderer.drawRoundedRect(rect.x + 3, rect.y + 3, rect.width - 6, rect.height - 6, 2, kButtonRadius, false);
    }
  } else {
    renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, selected ? 2 * kFrame : kFrame, kButtonRadius,
                             true);
  }
  const Rect box{rect.x + r3(8), rect.y, rect.width - 2 * r3(8), rect.height};
  drawText(renderer, UI_12_FONT_ID, box,
           rect.y + (rect.height + renderer.getFontAscenderSize(UI_12_FONT_ID) * 7 / 10) / 2, label, Align::Center,
           EpdFontFamily::BOLD, !primary);
}

void drawDottedOutline(const GfxRenderer& renderer, const Rect& rect) {
  for (int x = rect.x + kButtonRadius; x < rect.x + rect.width - kButtonRadius; x += 4) {
    renderer.fillRect(x, rect.y, 2, kFrame);
    renderer.fillRect(x, rect.y + rect.height - kFrame, 2, kFrame);
  }
  for (int y = rect.y + kButtonRadius; y < rect.y + rect.height - kButtonRadius; y += 4) {
    renderer.fillRect(rect.x, y, kFrame, 2);
    renderer.fillRect(rect.x + rect.width - kFrame, y, kFrame, 2);
  }
}

int valueFont(const GfxRenderer& renderer, const int preferred, const char* text, const int width) {
  if (display_charset::fits(text) && renderer.getTextWidth(preferred, text, EpdFontFamily::BOLD) <= width) {
    return preferred;
  }
  return UI_12_FONT_ID;
}

void formatDuration(const uint32_t minutes, char* out, const size_t size) {
  OrbitInkFormat::duration(minutes, out, size);
}

void drawMetricCard(const GfxRenderer& renderer, const Rect& card, const freeink::Icon& icon, const char* label,
                    const char* value, const bool selected) {
  // 01-home week card at (24, 374): icon (36, 386), label box (69, 382, 191 x 34) with its
  // baseline at 404.6, value box (36, 417, 222 x 46) with its baseline at 450.4.
  const auto dx = [&card](const int x) { return card.x + r3(x) - r3(24); };
  const auto dy = [&card](const int y) { return card.y + r3(y) - r3(374); };
  drawCard(renderer, card, selected);
  drawLucideIcon(renderer, icon, dx(36), dy(386));
  const int right = card.x + card.width - (dx(36) - card.x);
  drawText(renderer, UI_10_FONT_ID, Rect{dx(69), dy(382), right - dx(69), r3Span(382, 34)}, dy(405), label,
           Align::Start, EpdFontFamily::BOLD);
  if (!value || !value[0]) return;
  const int width = right - dx(36);
  const int font = valueFont(renderer, DISPLAY_FONT_ID, value, width);
  drawText(renderer, font, Rect{dx(36), dy(417), width, r3Span(417, 46)}, dy(450), value, Align::Start,
           EpdFontFamily::BOLD);
}

int batterySegments(const int percent) { return OrbitInkFormat::batterySegments(percent); }

// assets/icons/battery.md, drawn to whole pixels rather than rasterized: the 24-unit shell
// (2.5-19.5 x 6.5-17.5, terminal 20-22 x 10-14) keeps a white pixel between the shell and
// each of the three fixed segment slots at both sizes, which the 1-bit SVG raster did not.
void drawBattery(const GfxRenderer& renderer, const int x, const int y, const int size, const int percent,
                 const bool black) {
  const auto u = [size](const int tenths) { return (tenths * size + 120) / 240; };  // 24 units, in tenths
  const int stroke = std::max(2, (15 * size + 120) / 240);
  const int left = x + u(25);
  const int top = y + u(65);
  const int width = u(195) - u(25);
  const int height = u(175) - u(65);
  renderer.drawRoundedRect(left, top, width, height, stroke, std::max(1, u(16)), black);
  renderer.fillRect(x + u(200), y + u(100), std::max(2, u(220) - u(200)), u(140) - u(100), black);
  if (!OrbitInkFormat::batteryKnown(percent)) {
    // Unknown: an empty shell with a dash across it, never 0 %.
    const int dashWidth = width / 2;
    renderer.fillRect(left + (width - dashWidth) / 2, top + height / 2 - 1, dashWidth, 2, black);
    return;
  }
  const int innerLeft = left + stroke + 1;
  const int innerWidth = width - 2 * stroke - 2;
  const int innerTop = top + stroke + 1;
  const int innerHeight = height - 2 * stroke - 2;
  const int segment = (innerWidth - 2) / 3;  // two one-pixel gaps between three slots
  const int count = batterySegments(percent);
  for (int i = 0; i < count; i++) {
    renderer.fillRect(innerLeft + i * (segment + 1), innerTop, segment, innerHeight, black);
  }
}

bool chromeApplies() { return UITheme::hasBookOrbitHome() && gpio.hasTouch(); }

void drawStatusBand(const GfxRenderer& renderer) {
  // One status band for every OrbitInk screen, smaller than R3's 20 px figures (EEGO A4 field
  // report, 0.1.0-alpha.1): the clock and the percentage in the small UI font, the battery at
  // the small icon size, all centred on R3's band (rule at 44). The EEGO A4 joins Wi-Fi only
  // for a task, so it shows no Wi-Fi mark; the Metalio keeps it.
  const int screenWidth = renderer.getScreenWidth();
  // The clock and the battery sit in the top corners, which are rounded on the EEGO A4:
  // keep them clear of the panel's corner insets (beta.1 report: too close to the edges).
  const unsigned orientation = static_cast<unsigned>(renderer.getOrientation());
  const auto insets = renderer.getViewableInsets().rotated(orientation);
  const auto corners = renderer.getViewableInsets().corners(orientation);
  const int leftX = std::max<int>(kMargin, std::max<int>(insets.edges[3], corners[0]) + r3(6));
  const int rightX = screenWidth - std::max<int>(kMargin, std::max<int>(insets.edges[1], corners[1]) + r3(6));
  const int centre = kStatusRuleY / 2;
  const int textFont = SMALL_FONT_ID;
  const int baseline = centre + (renderer.getFontAscenderSize(textFont) * 2) / 5;
  const int textTop = centre - kStatusTextHeight / 2;
#ifdef SIMULATOR
  BaseTheme::noteDisplayStatusBarOriginY(textTop);
#endif
  char text[16];
  if (halClock.canDisplayTime() &&
      halClock.formatCurrentTime(text, sizeof(text), SETTINGS.clockUtcOffsetQ, SETTINGS.clockFormat == 1)) {
    drawText(renderer, textFont, Rect{leftX, textTop, r3Span(24, 130), kStatusTextHeight}, baseline, text, Align::Start,
             EpdFontFamily::BOLD);
  }
  // Unknown (a silent gauge) draws as a dash, never 0 %.
  const bool batteryKnown = powerManager.batteryPercentageKnown();
  const uint16_t percent = battery_level::shown(batteryKnown, batteryKnown ? powerManager.getBatteryPercentage() : 0);
  if (percent <= 100) {
    snprintf(text, sizeof(text), "%u%%", static_cast<unsigned>(percent));
  } else {
    snprintf(text, sizeof(text), "-");
  }
  // From the right margin: the battery, a small gap, the percentage, then the marks.
  const int batteryLeft = rightX - kSmallIcon;
  drawBattery(renderer, batteryLeft, centre - kSmallIcon / 2, kSmallIcon, percent);
  const int gap = r3(6);
  const int percentWidth = renderer.getTextWidth(textFont, text, EpdFontFamily::BOLD);
  const int percentLeft = batteryLeft - gap - percentWidth;
  drawText(renderer, textFont, Rect{percentLeft, textTop, percentWidth, kStatusTextHeight}, baseline, text, Align::End,
           EpdFontFamily::BOLD);
  int markRight = percentLeft - gap;
#if CROSSINK_DEVICE_METALIO_EINK4PLUS
  markRight -= kSmallIcon;
  drawLucideIcon(renderer, hasActiveStationWifiConnection() ? ORBITINK_SMALL_ICON(wifi) : ORBITINK_SMALL_ICON(wifi_off),
                 markRight, centre - kSmallIcon / 2);
  markRight -= gap;
#endif
  if (gpio.isUsbConnected()) {
    drawLucideIcon(renderer, ORBITINK_SMALL_ICON(battery_charging), markRight - kSmallIcon, centre - kSmallIcon / 2);
  }
  drawRule(renderer, kMargin, kStatusRuleY, screenWidth - 2 * kMargin);
}

Rect headingActionRect(const GfxRenderer& renderer) {
  return Rect{renderer.getScreenWidth() - r3(552) + kHeaderActionX, kHeaderActionY, kAction, kAction};
}

void drawHeading(const GfxRenderer& renderer, const char* title, const char* subtitle, const freeink::Icon* action) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int titleWidth = action ? r3Span(24, 416) : width;
  // The heading's serif (beta.4 concept): Latin only like the display font, which it falls
  // back to (and then UI_12 bold) for a title with any other character.
  const int font =
      display_charset::fits(title) ? SERIF_FONT_ID : valueFont(renderer, DISPLAY_FONT_ID, title, titleWidth);
  drawText(renderer, font, Rect{kMargin, kTitleTop, titleWidth, kTitleHeight}, r3(91), title, Align::Start,
           font == DISPLAY_FONT_ID ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
  if (subtitle && subtitle[0]) {
    drawText(renderer, UI_10_FONT_ID, Rect{kMargin, kSubtitleTop, width, kSubtitleHeight}, r3(124), subtitle);
  }
  if (action) drawLucideIcon(renderer, *action, renderer.getScreenWidth() - r3(552) + r3(477), r3(74));
}

Rect drawEmptyState(const GfxRenderer& renderer, const int top, const freeink::Icon& icon, const char* heading,
                    const char* explanation, const char* action) {
  // R3 01-home-empty, from the illustration's top (168): heading box +62, its baseline
  // +92; explanation +112 (baseline +151, second line +30); action 400 x 76 at +190.
  const int screenWidth = renderer.getScreenWidth();
  const int ref = r3(168);
  const auto at = [top, ref](const int reference) { return top + r3(reference) - ref; };
  drawLucideIcon(renderer, icon, (screenWidth - icon.w) / 2, top);
  drawText(renderer, TITLE_FONT_ID, Rect{r3(32), at(230), screenWidth - 2 * r3(32), r3Span(230, 44)}, at(260), heading,
           Align::Center);
  // One line sits in the middle of its 65-high box (baseline 319), two fill it (304, 334).
  const Rect box{r3(36), at(280), screenWidth - 2 * r3(36), r3Span(280, 65)};
  const bool oneLine = !explanation || renderer.getTextWidth(UI_10_FONT_ID, explanation) <= box.width;
  drawWrapped(renderer, UI_10_FONT_ID, box, oneLine ? at(319) : at(304), r3(30), explanation, 2, Align::Center);
  if (!action || !action[0]) return Rect{0, 0, 0, 0};
  const Rect button{r3(76), at(358), screenWidth - 2 * r3(76), kAction};
  drawButton(renderer, button, action, true);
  return button;
}
void drawBrandScreen(const GfxRenderer& renderer, const char* state, const char* detail) {
  // R3 13-system. The Metalio does not scale the A4 rows: it centres the block in its taller
  // screen, so each device has its own rows (box top, height, baseline).
#if ORBITINK_UI_DENSITY_HIGH
  // Mark (228, 425); wordmark (30, 664, 624 x 77); tagline (30, 744, 624 x 50); state (30, 1086, 624 x 59).
  constexpr int kLogoTop = 425, kNameTop = 664, kNameH = 77, kNameBase = 719, kTagTop = 744, kTagH = 50, kTagBase = 778,
                kStateTop = 1086, kStateH = 59, kStateBase = 1124;
#else
  // Mark (184, 236); wordmark (24, 429, 504 x 62); tagline (24, 494, 504 x 40); state (24, 663, 504 x 48).
  constexpr int kLogoTop = 236, kNameTop = 429, kNameH = 62, kNameBase = 473, kTagTop = 494, kTagH = 40, kTagBase = 521,
                kStateTop = 663, kStateH = 48, kStateBase = 694;
#endif
  const int screenWidth = renderer.getScreenWidth();
  const int width = screenWidth - 2 * kMargin;
  renderer.clearScreen();
  renderer.drawIcon(LogoR3, (screenWidth - kLogoR3Size) / 2, kLogoTop, kLogoR3Size);
  drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, kNameTop, width, kNameH}, kNameBase, tr(STR_ORBITINK_WORDMARK),
           Align::Center, EpdFontFamily::BOLD);
  drawText(renderer, UI_12_FONT_ID, Rect{kMargin, kTagTop, width, kTagH}, kTagBase, tr(STR_ORBITINK_TAGLINE),
           Align::Center);
  if (state && state[0]) {
    drawText(renderer, UI_12_FONT_ID, Rect{kMargin, kStateTop, width, kStateH}, kStateBase, state, Align::Center,
             EpdFontFamily::BOLD);
  }
  if (!detail || !detail[0]) return;
  // The explanation fills the band between the tagline and the state, in the body font, or
  // the small font when it needs more lines than the band holds: it is never cut.
  const int bandTop = kTagTop + kTagH + r3(12);
  const int bandBottom = kStateTop - r3(12);
  for (const int fontId : {UI_10_FONT_ID, SMALL_FONT_ID}) {
    const int lineHeight = std::max(1, renderer.getLineHeight(fontId));
    const int maxLines = std::max(1, (bandBottom - bandTop) / lineHeight);
    const auto lines = renderer.wrappedText(fontId, detail, width, maxLines + 1);
    if (static_cast<int>(lines.size()) > maxLines && fontId != SMALL_FONT_ID) continue;
    const int shown = std::min(static_cast<int>(lines.size()), maxLines);
    int y = bandTop + (bandBottom - bandTop - shown * lineHeight) / 2;
    for (int i = 0; i < shown; ++i, y += lineHeight) renderer.drawCenteredText(fontId, y, lines[i].c_str());
    return;
  }
}

bool brandScreenApplies(const bool hasTouch) { return hasTouch && UITheme::hasBookOrbitHome(); }
}  // namespace OrbitInkUi
