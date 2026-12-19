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
  // One native pixel and the button radius (design system: the only rounded corners).
  renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kButtonRadius, true);
  if (selected) drawFocus(renderer, rect);
}

void drawFocus(const GfxRenderer& renderer, const Rect& rect, const bool onDark) {
  // Focus (physical buttons): a light grey band under the row's own text and icons, inset
  // 2 px; a 2 px white outline on a filled control, where grey would not show.
  const int inset = kFocusInset;
  if (rect.width <= 2 * (inset + kFocusStroke) || rect.height <= 2 * (inset + kFocusStroke)) return;
  if (!onDark) {
    renderer.shadeRect(rect.x + inset, rect.y + inset, rect.width - 2 * inset, rect.height - 2 * inset);
    return;
  }
  renderer.drawRect(rect.x + inset, rect.y + inset, rect.width - 2 * inset, rect.height - 2 * inset, kFocusStroke,
                    false);
}

void drawProgress(const GfxRenderer& renderer, const Rect& track, const int permille, const bool onDark) {
  // A 1 px outline, white inside, filled from the left with the known share; never grey.
  if (track.width <= 2 || track.height <= 2) return;
  const int clamped = std::clamp(permille, 0, 1000);
  const bool ink = !onDark;
  renderer.fillRect(track.x, track.y, track.width, track.height, !ink);
  renderer.drawRect(track.x, track.y, track.width, track.height, kFrame, ink);
  const int inner = track.width - 2 * kFrame;
  const int filled = (inner * clamped + 500) / 1000;
  if (filled > 0) renderer.fillRect(track.x + kFrame, track.y + kFrame, filled, track.height - 2 * kFrame, ink);
}

void drawButton(const GfxRenderer& renderer, const Rect& rect, const char* label, const bool primary,
                const bool selected, const freeink::Icon* icon) {
  // Primary: solid black, white label. Secondary: 1 px outline, black label. 5/6 px radius.
  if (primary) {
    renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, kButtonRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kButtonRadius, true);
  }
  if (selected) drawFocus(renderer, rect, primary);
  // The button role: Inter Bold 10/14 pt. The icon and the label are centred as one group.
  const int font = UI_10_FONT_ID;
  const int inner = r3(8);
  const int gap = r3(8);
  const bool hasLabel = label && label[0];
  const int iconWidth = icon ? icon->w : 0;
  const int labelRoom = rect.width - 2 * inner - (icon && hasLabel ? iconWidth + gap : iconWidth);
  int labelWidth = hasLabel ? std::min(labelRoom, renderer.getTextWidth(font, label, EpdFontFamily::BOLD)) : 0;
  if (labelWidth < 0) labelWidth = 0;
  const int group = iconWidth + (icon && hasLabel ? gap : 0) + labelWidth;
  int x = rect.x + (rect.width - group) / 2;
  if (icon) {
    drawLucideIcon(renderer, *icon, x, rect.y + (rect.height - icon->h) / 2, !primary);
    x += iconWidth + (hasLabel ? gap : 0);
  }
  if (hasLabel) {
    drawTextInBox(renderer, font, Rect{x, rect.y, labelWidth, rect.height}, label, Align::Start, EpdFontFamily::BOLD,
                  !primary);
  }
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
  // beta4.json status: text boxes (y 6, 32 high) with the baseline at 28; battery 26/32 px
  // at y 10; Wi-Fi 20/25 px at y 12.
  const int baseline = r3(28);
  const int textTop = kStatusTextTop;
#ifdef SIMULATOR
  BaseTheme::noteDisplayStatusBarOriginY(textTop);
#endif
  char text[16];
  if (halClock.canDisplayTime() &&
      halClock.formatCurrentTime(text, sizeof(text), SETTINGS.clockUtcOffsetQ, SETTINGS.clockFormat == 1)) {
    drawText(renderer, textFont, Rect{leftX, textTop, r3Span(24, 150), kStatusTextHeight}, baseline, text,
             Align::Start);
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
  const int batteryLeft = rightX - kIcon;
  drawBattery(renderer, batteryLeft, r3(10), kIcon, percent);
  const int gap = r3(8);
  const int percentWidth = renderer.getTextWidth(textFont, text);
  const int percentLeft = batteryLeft - gap - percentWidth;
  drawText(renderer, textFont, Rect{percentLeft, textTop, percentWidth, kStatusTextHeight}, baseline, text, Align::End);
  int markRight = percentLeft - gap;
#if ORBITINK_DEVICE_METALIO_EINK4PLUS
  markRight -= kSmallIcon;
  drawLucideIcon(renderer, hasActiveStationWifiConnection() ? ORBITINK_SMALL_ICON(wifi) : ORBITINK_SMALL_ICON(wifi_off),
                 markRight, r3(12));
  markRight -= gap;
#endif
  if (gpio.isUsbConnected()) {
    drawLucideIcon(renderer, ORBITINK_SMALL_ICON(battery_charging), markRight - kSmallIcon, r3(12));
  }
  drawRule(renderer, kMargin, kStatusRuleY, screenWidth - 2 * kMargin);
}

namespace {
// A reference x measured from the right edge, so a wider calibrated canvas keeps the
// right-hand parts on its own margin.
int fromRight(const GfxRenderer& renderer, const int reference) {
  return renderer.getScreenWidth() - (r3(552) - r3(reference));
}
// A reference offset inside a book row (beta4.json Home other-1 starts at 401).
int rowY(const int top, const int offset) { return top + r3(401 + offset) - r3(401); }
}  // namespace

BookRowRects bookRowRects(const GfxRenderer& renderer, const int top) {
  BookRowRects out;
  out.cover = Rect{kMargin, rowY(top, 5), r3Span(24, 47), r3Span(406, 66)};
  const int actionX = fromRight(renderer, 452);
  out.action = Rect{actionX, rowY(top, 5), fromRight(renderer, 528) - actionX, r3Span(406, 66)};
  out.detail = Rect{kMargin, top, fromRight(renderer, 440) - kMargin, kBookRow};
  return out;
}

void drawCoverFrame(const GfxRenderer& renderer, const Rect& drawn, const bool black) {
  if (drawn.width <= 0 || drawn.height <= 0) return;
  renderer.drawRect(drawn.x, drawn.y, drawn.width, drawn.height, kFrame, black);
}

void drawCoverPlaceholderFrame(const GfxRenderer& renderer, const Rect& cover) { drawCoverFrame(renderer, cover); }

void drawBookRow(const GfxRenderer& renderer, const int top, const char* title, const char* author, const int permille,
                 const char* percent, const freeink::Icon* action, const bool selectedAction) {
  // beta4.json other-1 (from the row's top at 401): cover (24, 406) 47 x 66, title box
  // (83, 404) 355 x 30 baseline 425, author (83, 433) baseline 450, track (83, 461) 271 x 6,
  // percentage right-aligned in (362, 452) 65 x 23 baseline 468, button (452, 406) 76 x 66,
  // rule at 480.
  // The cover slot is the caller's: its drawing frames the picture itself
  // (drawCoverFrame()), a missing one as drawCoverPlaceholderFrame().
  const BookRowRects rects = bookRowRects(renderer, top);
  const int x = r3(83);
  const int textWidth = fromRight(renderer, 438) - x;
  drawText(renderer, UI_12_FONT_ID, Rect{x, rowY(top, 3), textWidth, r3Span(404, 30)}, rowY(top, 24),
           title ? title : "", Align::Start, EpdFontFamily::BOLD);
  if (author && author[0]) {
    drawText(renderer, SMALL_FONT_ID, Rect{x, rowY(top, 32), textWidth, r3Span(433, 24)}, rowY(top, 49), author);
  }
  if (permille >= 0) {
    drawProgress(renderer, Rect{x, rowY(top, 60), fromRight(renderer, 354) - x, r3Span(461, 6)}, permille);
    if (percent && percent[0]) {
      const int pctX = fromRight(renderer, 362);
      drawText(renderer, SMALL_FONT_ID, Rect{pctX, rowY(top, 51), fromRight(renderer, 427) - pctX, r3Span(452, 23)},
               rowY(top, 67), percent, Align::End);
    }
  } else if (percent && percent[0]) {
    // A finished or abandoned book: its status, in bold, where the track would be.
    drawText(renderer, SMALL_FONT_ID, Rect{x, rowY(top, 51), textWidth, r3Span(452, 23)}, rowY(top, 67), percent,
             Align::Start, EpdFontFamily::BOLD);
  }
  if (action) drawButton(renderer, rects.action, nullptr, false, selectedAction, action);
  drawRule(renderer, kMargin, rowY(top, 79), renderer.getScreenWidth() - 2 * kMargin);
}

void drawSectionLine(const GfxRenderer& renderer, const int top, const char* label, const char* link) {
  // beta4.json Home `other` / `all`: the section role in (24, 361) 300 x 34, baseline +23;
  // the link role right-aligned in (360, 361) 168 x 34.
  const int baseline = top + r3(384) - r3(361);
  const int height = r3Span(361, 34);
  int labelWidth = renderer.getScreenWidth() - 2 * kMargin;
  if (link && link[0]) {
    const int linkX = fromRight(renderer, 360);
    drawText(renderer, UI_10_FONT_ID, Rect{linkX, top, fromRight(renderer, 528) - linkX, height}, baseline, link,
             Align::End, EpdFontFamily::BOLD);
    labelWidth = fromRight(renderer, 324) - kMargin;
  }
  drawText(renderer, UI_12_FONT_ID, Rect{kMargin, top, labelWidth, height}, baseline, label, Align::Start,
           EpdFontFamily::BOLD);
}

Rect headingActionRect(const GfxRenderer& renderer) {
  return Rect{renderer.getScreenWidth() - r3(552) + kHeaderActionX, kHeaderActionY, kAction, kAction};
}

Rect headingSecondActionRect(const GfxRenderer& renderer) {
  const Rect first = headingActionRect(renderer);
  return Rect{first.x - kAction, first.y, kAction, kAction};
}

Rect headingBackRect() { return Rect{kMargin, kHeaderActionY, kAction, kAction}; }

int headingFont(const GfxRenderer& renderer, const char* title, const int width) {
  // The heading role is ChareInk7 Bold, Latin only: a title with any other character falls
  // back to the display role, then to UI_12 bold (international book and series names).
  if (display_charset::fits(title)) return SERIF_FONT_ID;
  return valueFont(renderer, DISPLAY_FONT_ID, title, width);
}

void drawHeader(const GfxRenderer& renderer, const char* title, const bool back, const freeink::Icon* action,
                const freeink::Icon* secondAction) {
  // beta4.json header: title box y 52, 56 high, baseline 91; back arrow (49, 67) in a 76 x 76
  // box from (24, 44), the title then from x 104; actions in 76 x 76 boxes from the right
  // margin, their 26/32 px icons centred (477 and 401 on the A4).
  const int screenWidth = renderer.getScreenWidth();
  const int left = back ? kTitleAfterBackX : kMargin;
  int right = screenWidth - kMargin;
  if (action) right = headingActionRect(renderer).x;
  if (action && secondAction) right = headingSecondActionRect(renderer).x;
  const int width = right - left;
  const int font = headingFont(renderer, title, width);
  drawText(renderer, font, Rect{left, kTitleTop, width, kTitleHeight}, kTitleBaseline, title, Align::Start,
           font == DISPLAY_FONT_ID ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
  if (back) drawLucideIcon(renderer, ORBITINK_ICON(back), kHeaderBackIconX, kHeaderIconY);
  if (action) {
    const Rect box = headingActionRect(renderer);
    drawLucideIcon(renderer, *action, box.x + (box.width - action->w) / 2, kHeaderIconY);
  }
  if (action && secondAction) {
    const Rect box = headingSecondActionRect(renderer);
    drawLucideIcon(renderer, *secondAction, box.x + (box.width - secondAction->w) / 2, kHeaderIconY);
  }
}

void drawHeading(const GfxRenderer& renderer, const char* title, const char* subtitle, const freeink::Icon* action) {
  drawHeader(renderer, title, false, action);
  // A subtitle is not part of the beta.4 header (one heading, no redundant subtitle); kept
  // for the inherited screens that still pass one, in the small role under the title.
  if (subtitle && subtitle[0]) {
    drawText(renderer, SMALL_FONT_ID,
             Rect{kMargin, kSubtitleTop, renderer.getScreenWidth() - 2 * kMargin, kSubtitleHeight},
             kSubtitleTop + (kSubtitleHeight * 69 + 50) / 100, subtitle);
  }
}

Rect emptyStateButtonRect(const GfxRenderer& renderer, const int top) {
  return Rect{kMargin, top + r3(428) - r3(230), renderer.getScreenWidth() - 2 * kMargin, r3Span(428, 64)};
}

Rect drawEmptyState(const GfxRenderer& renderer, const int top, const freeink::Icon& icon, const char* heading,
                    const char* explanation, const char* action, const char* secondary, Rect* secondaryRect) {
  // beta4.json `empty`, from the 48/60 px symbol's top (230 on the A4): title (24, 296,
  // 504 x 40) baseline 324 in the book-title role; explanation (40, 343, 472 x 66) in the
  // body role, two lines at most, baseline 365, step 30; primary (24, 428, 504 x 64);
  // secondary (24, 504, 504 x 58). An absent action closes its gap.
  const int screenWidth = renderer.getScreenWidth();
  const int ref = r3(230);
  const auto at = [top, ref](const int reference) { return top + r3(reference) - ref; };
  drawLucideIcon(renderer, icon, (screenWidth - icon.w) / 2, top);
  const int titleWidth = screenWidth - 2 * kMargin;
  const int titleFont = display_charset::fits(heading) ? TITLE_FONT_ID : UI_12_FONT_ID;
  drawText(renderer, titleFont, Rect{kMargin, at(296), titleWidth, r3Span(296, 40)}, at(324), heading, Align::Center,
           EpdFontFamily::BOLD);
  const Rect box{r3(40), at(343), screenWidth - 2 * r3(40), r3Span(343, 66)};
  drawWrapped(renderer, UI_12_FONT_ID, box, at(365), r3(30), explanation, 2, Align::Center);
  if (secondaryRect) *secondaryRect = Rect{0, 0, 0, 0};
  if (!action || !action[0]) return Rect{0, 0, 0, 0};
  const Rect button = emptyStateButtonRect(renderer, top);
  drawButton(renderer, button, action, true);
  if (secondary && secondary[0]) {
    const Rect second{kMargin, at(504), screenWidth - 2 * kMargin, r3Span(504, 58)};
    drawButton(renderer, second, secondary, false);
    if (secondaryRect) *secondaryRect = second;
  }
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
