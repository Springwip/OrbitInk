#include "OrbitInkUi.h"

#include <DisplayCharset.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

#include "CrossPointSettings.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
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

int middleBaseline(const GfxRenderer& renderer, const int fontId, const int y, const int height) {
  // Half of the ascender less the descender: 0.36 em of Instrument Sans and of Inter.
  return y + (height * 97 + renderer.getFontAscenderSize(fontId) * 72 - 97) / 194;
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

namespace {
// The chevron after a link's text.
const freeink::Icon& linkIcon() { return ORBITINK_LINK_ICON(chevron_right); }
}  // namespace

int arrowLinkWidth(const GfxRenderer& renderer, const int fontId, const char* text, const EpdFontFamily::Style style) {
  const freeink::Icon& arrow = linkIcon();
  return renderer.getTextWidth(fontId, text, style) + kLinkGap + arrow.w;
}

int drawArrowLink(const GfxRenderer& renderer, const int fontId, const Rect& box, const int baseline, const char* text,
                  const Align align, const EpdFontFamily::Style style) {
  const freeink::Icon& arrow = linkIcon();
  const int textWidth = renderer.getTextWidth(fontId, text, style);
  const int width = std::min(box.width, textWidth + kLinkGap + arrow.w);
  const int x = alignedX(box, width, align);
  drawText(renderer, fontId, Rect{x, box.y, width - kLinkGap - arrow.w, box.height}, baseline, text, Align::Start,
           style);
  // The arrow sits on the middle of the text's line.
  const int middle = baseline - renderer.getFontAscenderSize(fontId) * (ORBITINK_UI_DENSITY_HIGH ? 37 : 40) / 100;
  drawLucideIcon(renderer, arrow, x + width - arrow.w, middle - arrow.h / 2);
  return width;
}

namespace {
// A cut last line ends on a whole word, "of the..." rather than "of the Nor...", unless the cut
// word would have fitted without the ellipsis.
void endOnWord(const GfxRenderer& renderer, const int fontId, const int width, const char* text,
               std::vector<std::string>& lines, const EpdFontFamily::Style style) {
  static constexpr std::string_view kEllipsis = "\xE2\x80\xA6";
  std::string& last = lines.back();
  const std::string_view whole(text);
  if (last.size() <= kEllipsis.size() || whole.ends_with(last) || !std::string_view(last).ends_with(kEllipsis)) return;
  const std::string kept = last.substr(0, last.size() - kEllipsis.size());
  const size_t space = kept.rfind(' ');
  // The line starts where the lines above it end, one space between each.
  size_t start = 0;
  for (size_t i = 0; i + 1 < lines.size(); i++) start += lines[i].size() + 1;
  if (space == std::string::npos || start + kept.size() >= whole.size() || whole.substr(start, kept.size()) != kept ||
      whole[start + kept.size()] == ' ')
    return;
  const std::string line(whole.substr(start, whole.find(' ', start + kept.size()) - start));
  if (renderer.getTextWidth(fontId, line.c_str(), style) <= width) return;
  last = kept.substr(0, space).append(kEllipsis);
}
}  // namespace

int drawWrapped(const GfxRenderer& renderer, const int fontId, const Rect& box, const int firstBaseline,
                const int lineStep, const char* text, const int maxLines, const Align align,
                const EpdFontFamily::Style style, const bool black) {
  if (!text || !text[0] || maxLines <= 0) return 0;
  auto lines = renderer.wrappedText(fontId, text, box.width, maxLines, style);
  if (lines.size() > 1 && static_cast<int>(lines.size()) == maxLines)
    endOnWord(renderer, fontId, box.width, text, lines, style);
  int baseline = firstBaseline;
  for (const auto& line : lines) {
    drawText(renderer, fontId, box, baseline, line.c_str(), align, style, black);
    baseline += lineStep;
  }
  return static_cast<int>(lines.size());
}

void drawRule(const GfxRenderer& renderer, const int x, const int y, const int width) {
  renderer.fillRect(x, y, width, kRule);
  renderer.toneInk(x, y, width, kRule, kToneRule);
}

void toneQuiet(const GfxRenderer& renderer, const Rect& box) {
  renderer.toneInk(box.x, box.y, box.width, box.height, kToneQuiet);
}

void toneOutline(const GfxRenderer& renderer, const Rect& rect, const int radius) {
  const int band = std::max(kFrame, radius);
  renderer.toneInk(rect.x, rect.y, rect.width, band, kToneRule);
  renderer.toneInk(rect.x, rect.y + rect.height - band, rect.width, band, kToneRule);
  renderer.toneInk(rect.x, rect.y, band, rect.height, kToneRule);
  renderer.toneInk(rect.x + rect.width - band, rect.y, band, rect.height, kToneRule);
}

void fadeSurface(const GfxRenderer& renderer, const Rect& rect, const int degrees, const int from, const int to,
                 const int endPercent, const int radius) {
  // The line through the middle whose ends are square to the two opposite corners.
  const float angle = static_cast<float>(degrees) * 3.14159265f / 180.0f;
  const float sine = std::sin(angle);
  const float cosine = std::cos(angle);
  const float half = (std::fabs(rect.width * sine) + std::fabs(rect.height * cosine)) / 2.0f;
  const float x = rect.x + rect.width / 2.0f;
  const float y = rect.y + rect.height / 2.0f;
  ToneLayer::Fade fade;
  fade.x0 = static_cast<int16_t>(x - half * sine);
  fade.y0 = static_cast<int16_t>(y + half * cosine);
  fade.x1 = static_cast<int16_t>(x + half * sine);
  fade.y1 = static_cast<int16_t>(y - half * cosine);
  fade.from = static_cast<uint8_t>(from);
  fade.via = fade.to = static_cast<uint8_t>(to);
  fade.viaPercent = static_cast<uint8_t>(endPercent);
  renderer.toneSurface(rect.x, rect.y, rect.width, rect.height, fade, radius);
}

void drawCard(const GfxRenderer& renderer, const Rect& rect, const bool selected) {
  // One native pixel and the button radius (design system: the only rounded corners).
  renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kButtonRadius, true);
  toneOutline(renderer, rect, kButtonRadius);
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

void drawProgress(const GfxRenderer& renderer, const Rect& slot, const int permille, const bool onDark) {
  // A 1 px outline, white inside, filled from the left with the known share.
  if (slot.width <= 2 || slot.height <= 2) return;
#if ORBITINK_UI_DENSITY_HIGH
  const Rect track{slot.x, slot.y + (slot.height - kTrack) / 2, slot.width, kTrack};
#else
  const Rect& track = slot;
#endif
  const int clamped = std::clamp(permille, 0, 1000);
  const bool ink = !onDark;
  renderer.fillRect(track.x, track.y, track.width, track.height, !ink);
  renderer.drawRect(track.x, track.y, track.width, track.height, kFrame, ink);
  const int inner = track.width - 2 * kFrame;
  const int filled = (inner * clamped + 500) / 1000;
  if (!onDark) {
    renderer.toneSurface(track.x, track.y, track.width, track.height, kToneTrack * 16);
    renderer.toneInk(track.x, track.y, track.width, track.height, kToneTrack);
  }
#if ORBITINK_UI_DENSITY_HIGH
  // The known share takes the track's whole height, over its grey.
  if (filled > 0) renderer.fillRect(track.x, track.y, filled + kFrame, track.height, ink);
#else
  if (filled > 0) renderer.fillRect(track.x + kFrame, track.y + kFrame, filled, track.height - 2 * kFrame, ink);
#endif
}

#if ORBITINK_UI_DENSITY_HIGH
void drawButtonFace(const GfxRenderer& renderer, const Rect& rect, const char* label, const freeink::Icon* icon,
                    const bool trailing, const bool black, int font) {
  constexpr int kInner = 9;
  constexpr int kIconGap = 12;
  const bool hasLabel = label && label[0];
  const int iconWidth = icon ? icon->w + (hasLabel ? kIconGap : 0) : 0;
  const int room = rect.width - 2 * kInner - iconWidth;
  int width = hasLabel ? renderer.getTextWidth(font, label) : 0;
  if (width > room) {
    // The quiet action's size, then the small one, before a label takes two lines or is cut.
    font = OrbitInkType::actionOutline();
    width = renderer.getTextWidth(font, label);
    if (width > room) {
      font = uiFont(UiFace::Sans700, 23);
      width = renderer.getTextWidth(font, label);
    }
  }
  const int step = renderer.getLineHeight(font) * 9 / 10;
  const bool twoLines = width > room && rect.height >= 2 * step + 6;
  width = std::clamp(width, 0, std::max(0, room));
  const int left = rect.x + (rect.width - iconWidth - width) / 2;
  if (icon) {
    const int iconX = trailing ? left + width + iconWidth - icon->w : left;
    drawLucideIcon(renderer, *icon, iconX, rect.y + (rect.height - icon->h + 1) / 2, black);
  }
  if (!hasLabel) return;
  const Rect box{trailing ? left : left + iconWidth, rect.y, width, rect.height};
  const int baseline = middleBaseline(renderer, font, rect.y, rect.height);
  if (twoLines)
    drawWrapped(renderer, font, box, baseline - step / 2, step, label, 2, Align::Center, EpdFontFamily::REGULAR, black);
  else
    drawText(renderer, font, box, baseline, label, Align::Start, EpdFontFamily::REGULAR, black);
}
#endif

void drawButton(const GfxRenderer& renderer, const Rect& rect, const char* label, const bool primary,
                const bool selected, const freeink::Icon* icon, const bool trailing) {
  // Primary: solid black, white label. Secondary: 1 px outline, black label. 5/6 px radius.
  if (primary) {
    renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, kButtonRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kOutlineRadius, true);
    toneOutline(renderer, rect, kOutlineRadius);
  }
  if (selected) drawFocus(renderer, rect, primary);
#if ORBITINK_UI_DENSITY_HIGH
  drawButtonFace(renderer, rect, label, icon, trailing, !primary,
                 primary ? OrbitInkType::action() : OrbitInkType::actionOutline());
#else
  // The icon and the label are centred as one group. A label too long for its button falls
  // back to a smaller font before it is cut.
  const int inner = r3(8);
  const int gap = rect.width >= r3(400) ? 10 : 7;
  const bool hasLabel = label && label[0];
  const int iconWidth = icon ? icon->w : 0;
  const int labelRoom = rect.width - 2 * inner - (icon && hasLabel ? iconWidth + gap : iconWidth);
  // A full-width secondary button reads as the primary above it; a narrow primary beside
  // another button takes the small role with it.
  const bool large = rect.width >= (primary ? (ORBITINK_UI_DENSITY_HIGH ? 225 : 200) : r3(400));
  int font = large ? UI_12_FONT_ID : SMALL_FONT_ID;
  int labelWidth = hasLabel ? renderer.getTextWidth(font, label, EpdFontFamily::BOLD) : 0;
  if (large && labelWidth > labelRoom) {
    font = UI_10_FONT_ID;
    labelWidth = renderer.getTextWidth(font, label, EpdFontFamily::BOLD);
  }
  // Then a small label goes on two lines.
  const bool twoLines = !large && labelWidth > labelRoom && rect.height >= 2 * renderer.getLineHeight(font);
  labelWidth = std::clamp(labelWidth, 0, std::max(0, labelRoom));
  const int group = iconWidth + (icon && hasLabel ? gap : 0) + labelWidth;
  const int left = rect.x + (rect.width - group) / 2;
  if (icon) {
    const int iconX = trailing ? left + group - iconWidth : left;
    drawLucideIcon(renderer, *icon, iconX, rect.y + (rect.height - icon->h) / 2, !primary);
  }
  if (hasLabel) {
    const int labelX = icon && !trailing ? left + iconWidth + gap : left;
    // Centred on the capitals' height, whatever the button's.
    const int baseline = rect.y + (rect.height + renderer.getFontAscenderSize(font) * 3 / 4) / 2;
    const int step = renderer.getLineHeight(font) * 9 / 10;
    if (twoLines)
      drawWrapped(renderer, font, Rect{labelX, rect.y, labelWidth, rect.height}, baseline - step / 2, step, label, 2,
                  Align::Center, EpdFontFamily::BOLD, !primary);
    else
      drawText(renderer, font, Rect{labelX, rect.y, labelWidth, rect.height}, baseline, label, Align::Start,
               EpdFontFamily::BOLD, !primary);
  }
#endif
}

namespace {
int tabFont(const Tabs& tabs, const bool active) {
#if ORBITINK_UI_DENSITY_HIGH
  return uiFont(active ? UiFace::Sans700 : UiFace::Sans530, tabs.pixels);
#else
  (void)active;
  return tabs.pixels;
#endif
}

int tabTextWidth(const GfxRenderer& renderer, const Tabs& tabs, const int index) {
  const bool active = index == tabs.active;
  return renderer.getTextWidth(tabFont(tabs, active), tabs.labels[index],
                               active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
}
}  // namespace

Rect tabRect(const GfxRenderer& renderer, const Tabs& tabs, const int index) {
  constexpr int kPackedGap = 25;
  constexpr int kPackedInset = 5;
  int before = 0;
  int total = 0;
  for (int i = 0; i < tabs.count; i++) {
    const int width = tabTextWidth(renderer, tabs, i);
    if (i < index) before += width;
    total += width;
  }
  const int width = tabTextWidth(renderer, tabs, index);
  if (tabs.packed) {
    return Rect{tabs.bar.x + before + index * (2 * kPackedInset + kPackedGap), tabs.bar.y, width + 2 * kPackedInset,
                tabs.bar.height};
  }
  // The space the labels leave is shared equally between the cells.
  const int spare = tabs.bar.width - total;
  const int left = before + spare * index / tabs.count;
  return Rect{tabs.bar.x + left, tabs.bar.y, before + width + spare * (index + 1) / tabs.count - left, tabs.bar.height};
}

void drawTabs(const GfxRenderer& renderer, const Tabs& tabs) {
  constexpr int kMarker = ORBITINK_UI_DENSITY_HIGH ? 2 : kNavMarkerHeight;
  for (int i = 0; i < tabs.count; i++) {
    const Rect tab = tabRect(renderer, tabs, i);
    const bool active = i == tabs.active;
    const int font = tabFont(tabs, active);
    drawText(renderer, font, tab,
             middleBaseline(renderer, font, tab.y, tab.height - kRule - kMarker) - (ORBITINK_UI_DENSITY_HIGH ? 1 : 0),
             tabs.labels[i], Align::Center, active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
    if (active) renderer.fillRect(tab.x, tab.y + tab.height - kMarker - kRule, tab.width, kMarker);
  }
  drawRule(renderer, tabs.bar.x, tabs.bar.y + tabs.bar.height - kRule, tabs.bar.width);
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
#if ORBITINK_UI_DENSITY_HIGH
  if (OrbitInkFormat::batteryKnown(percent)) {
    static constexpr const freeink::Icon* kStatus[] = {
        &ORBITINK_STATUS_ICON(battery), &ORBITINK_STATUS_ICON(battery_low), &ORBITINK_STATUS_ICON(battery_medium),
        &ORBITINK_STATUS_ICON(battery_full)};
    static constexpr const freeink::Icon* kSmall[] = {&ORBITINK_SMALL_ICON(battery), &ORBITINK_SMALL_ICON(battery_low),
                                                      &ORBITINK_SMALL_ICON(battery_medium),
                                                      &ORBITINK_SMALL_ICON(battery_full)};
    drawLucideIcon(renderer, *(size < kSmallIcon ? kStatus : kSmall)[batterySegments(percent)], x, y, black);
    return;
  }
#endif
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
  // One status band for every OrbitInk screen: the clock, the percentage and the battery. The
  // EEGO A4 joins Wi-Fi only for a task, so it shows no Wi-Fi mark; the Metalio keeps it.
  const int screenWidth = renderer.getScreenWidth();
  // The clock and the battery sit in the top corners, which are rounded on the EEGO A4:
  // keep them clear of the panel's corner insets (beta.1 report: too close to the edges).
  const unsigned orientation = static_cast<unsigned>(renderer.getOrientation());
  const auto insets = renderer.getViewableInsets().rotated(orientation);
  const auto corners = renderer.getViewableInsets().corners(orientation);
  const int leftX = std::max<int>(kMargin, std::max<int>(insets.edges[3], corners[0]) + r3(6));
  const int rightX = screenWidth - std::max<int>(kMargin, std::max<int>(insets.edges[1], corners[1]) + r3(6));
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kStatusBaseline = 37;
  constexpr int kMarkTop = 17;
  constexpr int kMarkGap = 10;
#ifdef SIMULATOR
  BaseTheme::noteDisplayStatusBarOriginY(kStatusTextTop);
#endif
  const int font = OrbitInkType::status();
  char text[16];
  if (halClock.canDisplayTime() &&
      halClock.formatCurrentTime(text, sizeof(text), SETTINGS.clockUtcOffsetQ, SETTINGS.clockFormat == 1)) {
    drawText(renderer, font, Rect{leftX, 0, 200, kStatusBand}, kStatusBaseline, text);
  }
  const bool batteryKnown = powerManager.batteryPercentageKnown();
  const uint16_t percent = battery_level::shown(batteryKnown, batteryKnown ? powerManager.getBatteryPercentage() : 0);
  snprintf(text, sizeof(text), percent <= 100 ? "%u\xC2\xA0%%" : "-", static_cast<unsigned>(percent));
  // From the right margin: the battery, the percentage, then the marks.
  int x = rightX - 25;
  drawBattery(renderer, x, kMarkTop, 25, percent);
  const int width = renderer.getTextWidth(font, text);
  x -= kMarkGap + width;
  drawText(renderer, font, Rect{x, 0, width, kStatusBand}, kStatusBaseline, text);
  const auto mark = [&](const freeink::Icon& icon) {
    x -= kMarkGap + icon.w;
    drawLucideIcon(renderer, icon, x, kMarkTop);
  };
  if (Frontlight.isOn()) mark(ORBITINK_STATUS_ICON(light));
  mark(hasActiveStationWifiConnection() ? ORBITINK_STATUS_ICON(wifi) : ORBITINK_STATUS_ICON(wifi_off));
  if (gpio.isUsbConnected()) mark(ORBITINK_STATUS_ICON(battery_charging));
#else
  // The A4's frame hides the first rows of the panel: the clock and the marks stand midway
  // between the visible edge and the rule.
  constexpr int textFont = UI_10_FONT_ID;
  constexpr int baseline = 34;
  constexpr int markTop = 15;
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
    snprintf(text, sizeof(text), "%u\xC2\xA0%%", static_cast<unsigned>(percent));
  } else {
    snprintf(text, sizeof(text), "-");
  }
  // From the right margin: the battery, a small gap, the percentage, then the marks.
  const int batteryLeft = rightX - kSmallIcon;
  drawBattery(renderer, batteryLeft, markTop, kSmallIcon, percent);
  constexpr int gap = 9;
  const int percentWidth = renderer.getTextWidth(textFont, text);
  const int percentLeft = batteryLeft - gap - percentWidth;
  drawText(renderer, textFont, Rect{percentLeft, textTop, percentWidth, kStatusTextHeight}, baseline, text, Align::End);
  const int markRight = percentLeft - gap;
  if (gpio.isUsbConnected()) {
    drawLucideIcon(renderer, ORBITINK_SMALL_ICON(battery_charging), markRight - kSmallIcon, markTop);
  }
  drawRule(renderer, kMargin, kStatusRuleY, screenWidth - 2 * kMargin);
#endif
}

namespace {
// A reference x measured from the right edge, so a wider calibrated canvas keeps the
// right-hand parts on its own margin.
int fromRight(const GfxRenderer& renderer, const int reference) {
  return renderer.getScreenWidth() - (r3(552) - r3(reference)) - kMarginShift;
}
// A reference offset inside a book row (measured from the Home's first one, at 392).
[[maybe_unused]] int rowY(const int top, const int offset) { return top + r3(392 + offset) - r3(392); }
}  // namespace

BookRowRects bookRowRects(const GfxRenderer& renderer, const int top, const int height) {
  BookRowRects out;
#if ORBITINK_UI_DENSITY_HIGH
  out.cover = Rect{kMargin, top + (height - kRule - 86 + 1) / 2, 57, 86};
  out.action = Rect{renderer.getScreenWidth() - kMargin - 78, top + 2, 78, height - 5};
  out.detail = Rect{kMargin, top, out.action.x - kMargin, height};
#else
  // A 42 x 63 cover and a 72 px square action.
  constexpr int kCoverWidth = 42, kCoverHeight = 63, kSide = 72, kSideGap = 8;
  out.cover = Rect{kMargin, top + (height - kCoverHeight) / 2 - (height > 75 ? 1 : 0), kCoverWidth, kCoverHeight};
  const int actionX = renderer.getScreenWidth() - kMargin - kSide;
  out.action = Rect{actionX, top + (height > 75 ? 2 : 0), kSide, kSide};
  out.detail = Rect{kMargin, top, actionX - kSideGap - kMargin, height};
#endif
  return out;
}

void drawCoverFrame(const GfxRenderer& renderer, const Rect& drawn, const bool black) {
  if (drawn.width <= 0 || drawn.height <= 0) return;
  renderer.drawRect(drawn.x, drawn.y, drawn.width, drawn.height, kFrame, black);
}

void drawMissingCover(const GfxRenderer& renderer, const Rect& slot, const bool onBlack) {
  renderer.fillRect(slot.x, slot.y, slot.width, slot.height, false);
  renderer.drawRect(slot.x, slot.y, slot.width, slot.height, !onBlack);
#if ORBITINK_UI_DENSITY_HIGH
  if (!onBlack) toneOutline(renderer, slot);
  // The book, a third of the cover's width, above "No cover".
  const freeink::Icon& picture = slot.width >= 400   ? icon_oi_book_146
                                 : slot.width >= 175 ? icon_oi_book_66
                                 : slot.width >= 130 ? icon_oi_book_50
                                 : slot.width >= 90  ? icon_oi_book_33
                                 : slot.width >= 65  ? ORBITINK_LINK_ICON(book)
                                 : slot.width >= 50  ? icon_oi_book_19
                                                     : icon_oi_book_15;
  const int font = uiFont(UiFace::Sans600, std::max(4, (slot.width * 76 + 500) / 1000));
#else
  const freeink::Icon& picture = slot.width >= 100  ? ORBITINK_LARGE_ICON(book)
                                 : slot.width >= 60 ? ORBITINK_ICON(book)
                                                    : icon_oi_book_14;
  // On a narrower cover the words would be under 7 px high: only their place is kept.
  const int font = slot.width >= 100 ? CAPTION_FONT_ID : 0;
#endif
  if (slot.width < picture.w + 8) return;
  // The gap and the caption's line height.
  const int caption = 12 + slot.width * 85 / 1000;
  const int top = slot.y + (slot.height - picture.h - caption) / 2;
  drawLucideIcon(renderer, picture, slot.x + (slot.width - picture.w) / 2, top, !onBlack);
  if (font) {
    drawText(renderer, font, slot, top + picture.h + 12 + slot.width * 66 / 1000, tr(STR_NO_COVER), Align::Center,
             EpdFontFamily::REGULAR, !onBlack);
  }
}

#if ORBITINK_UI_DENSITY_HIGH
namespace {
constexpr int kRowTextX = 116;
constexpr int kRowTitleStep = 32;
constexpr int kRowAuthorStep = 31;
constexpr int kRowLines = 2;

int rowTitleFont(const bool compact) { return compact ? uiFont(UiFace::Sans600, 27) : OrbitInkType::rowLabel(); }

// Where the text column of a row ends, before its state and its action or chevron.
int rowTextRight(const GfxRenderer& renderer, const char* state) {
  int right = renderer.getScreenWidth() - kMargin - 78 - 8;
  if (state && state[0]) right -= renderer.getTextWidth(OrbitInkType::meta(), state) + 12;
  return right;
}

int lineCount(const GfxRenderer& renderer, const int font, const char* text, const int width) {
  if (!text || !text[0]) return 0;
  if (renderer.getTextWidth(font, text) <= width) return 1;
  return static_cast<int>(renderer.wrappedText(font, text, width, kRowLines).size());
}
}  // namespace

int bookRowHeight(const GfxRenderer& renderer, const char* title, const char* author, const char* state,
                  const bool compact) {
  const int width = rowTextRight(renderer, state) - kRowTextX;
  const int titleFont = rowTitleFont(compact);
  const int titles = std::max(1, lineCount(renderer, titleFont, title, width));
  const int authors = lineCount(renderer, OrbitInkType::meta(), author, width);
  const int step = compact ? kRowTitleStep : renderer.getFontAscenderSize(titleFont) * 120 / 97;
  return std::max(kBookRow, titles * step + authors * kRowAuthorStep + 11);
}

void drawBookRow(const GfxRenderer& renderer, const int top, const int height, const char* title, const char* author,
                 const char* state, const freeink::Icon* action, const bool selectedAction, const bool compact) {
  const BookRowRects rects = bookRowRects(renderer, top, height);
  const int middle = top + (height - kRule) / 2;
  if (action && selectedAction) drawFocus(renderer, rects.action);
  const freeink::Icon& icon = action ? *action : ORBITINK_SMALL_ICON(chevron_right);
  drawLucideIcon(renderer, icon, rects.action.x + (rects.action.width - icon.w + 1) / 2, middle - icon.h / 2);
  const int right = rowTextRight(renderer, state);
  if (state && state[0]) {
    const int font = OrbitInkType::meta();
    drawText(renderer, font, Rect{right + 12, top, renderer.getTextWidth(font, state), height},
             middleBaseline(renderer, font, top, height - kRule), state);
  }
  const int width = right - kRowTextX;
  const int titleFont = rowTitleFont(compact);
  const int authorFont = OrbitInkType::meta();
  const int titleStep = compact ? kRowTitleStep : renderer.getFontAscenderSize(titleFont) * 120 / 97;
  const int titles = std::max(1, lineCount(renderer, titleFont, title, width));
  const int authors = lineCount(renderer, authorFont, author, width);
  // The two texts, one under the other, are centred on the row together.
  constexpr int kGap = 3;
  int y = middle - (titles * titleStep + kGap + authors * kRowAuthorStep + 1) / 2;
  drawWrapped(renderer, titleFont, Rect{kRowTextX, y, width, titles * titleStep},
              middleBaseline(renderer, titleFont, y, titleStep), titleStep, title, titles);
  y += titles * titleStep + kGap;
  drawWrapped(renderer, authorFont, Rect{kRowTextX, y, width, authors * kRowAuthorStep},
              middleBaseline(renderer, authorFont, y, kRowAuthorStep), kRowAuthorStep, author, authors);
  drawRule(renderer, kMargin, top + height - kRule, renderer.getScreenWidth() - 2 * kMargin);
}

void drawSectionLine(const GfxRenderer& renderer, const int baseline, const char* label, const char* link,
                     const int pixels) {
  const int font = uiFont(UiFace::Title660, pixels, -20);
  int right = renderer.getScreenWidth() - kMargin;
  if (link && link[0]) {
    // The link's line is centred on the heading's.
    const int linkFont = OrbitInkType::link();
    const Rect box{kMargin, baseline - pixels, right - kMargin, pixels};
    right -= drawArrowLink(renderer, linkFont, box, baseline + 1, link, Align::End) + 12;
  }
  drawText(renderer, font, Rect{kMargin, baseline - pixels, right - kMargin, pixels}, baseline, label);
}
#else
int bookRowHeight(const GfxRenderer& renderer, const char*, const char*, const char*, bool) {
  (void)renderer;
  return kBookRow;
}

void drawBookRow(const GfxRenderer& renderer, const int top, const int height, const char* title, const char* author,
                 const char* state, const freeink::Icon* action, const bool selectedAction, const bool compact) {
  (void)compact;
  // The title's and the author's baselines and the state's, from the middle of the row. The
  // cover slot is the caller's: its drawing frames the picture itself (drawCoverFrame()), a
  // missing one as drawMissingCover().
  constexpr int kTitleRise = 2, kLoneTitleDrop = 9, kAuthorDrop = 22, kStateDrop = 7, kTextGap = 12;
  const BookRowRects rects = bookRowRects(renderer, top, height);
  const int middle = top + (height - kRule) / 2;
  const int x = rects.cover.x + rects.cover.width + kTextGap;
  int right = renderer.getScreenWidth() - kMargin;
  if (action) {
    drawButton(renderer, rects.action, nullptr, false, selectedAction, action);
    right = rects.action.x - 8;
  } else {
    const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
    right -= chevron.w;
    drawLucideIcon(renderer, chevron, right, middle - chevron.h / 2);
    right -= kTextGap;
  }
  if (state && state[0]) {
    const int width = renderer.getTextWidth(SMALL_FONT_ID, state);
    right -= width;
    drawText(renderer, SMALL_FONT_ID, Rect{right, top, width, height}, middle + kStateDrop, state);
    right -= kTextGap;
  }
  const Rect text{x, top, right - x, height};
  const bool hasAuthor = author && author[0];
  drawText(renderer, renderer.filenameFontId(UI_12_FONT_ID), text, middle + (hasAuthor ? -kTitleRise : kLoneTitleDrop),
           title ? title : "", Align::Start, EpdFontFamily::BOLD);
  if (hasAuthor) drawText(renderer, renderer.filenameFontId(SMALL_FONT_ID), text, middle + kAuthorDrop, author);
  drawRule(renderer, kMargin, top + height - kRule, renderer.getScreenWidth() - 2 * kMargin);
}

void drawSectionLine(const GfxRenderer& renderer, const int baseline, const char* label, const char* link,
                     const int pixels) {
  (void)pixels;
  // The label in the book-title role, UI_12 bold when the serif cannot set it; the link in
  // the small bold role, its chevron against the margin.
  const int top = baseline - (r3(384) - r3(361));
  const int height = r3Span(361, 34);
  int right = fromRight(renderer, 528);
  if (link && link[0]) {
    const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
    const int width = renderer.getTextWidth(SMALL_FONT_ID, link, EpdFontFamily::BOLD);
    right -= chevron.w;
    drawLucideIcon(renderer, chevron, right, baseline - 8 - chevron.h / 2);
    right -= r3(4) + width;
    drawText(renderer, SMALL_FONT_ID, Rect{right, top, width, height}, baseline - 1, link, Align::Start,
             EpdFontFamily::BOLD);
    right -= r3(12);
  }
  drawText(renderer, display_charset::fits(label) ? TITLE_FONT_ID : UI_12_FONT_ID,
           Rect{kMargin, top, right - kMargin, height}, baseline, label, Align::Start, EpdFontFamily::BOLD);
}
#endif

void drawHeaderActionIcon(const GfxRenderer& renderer, const Rect& box, const freeink::Icon& icon) {
  drawLucideIcon(renderer, icon, box.x + box.width - kHeaderActionInset - icon.w, kHeaderIconY);
}

Rect headingActionRect(const GfxRenderer& renderer) {
  return Rect{renderer.getScreenWidth() - r3(552) + kHeaderActionX, kHeaderActionY, kAction, kAction};
}

Rect headingSecondActionRect(const GfxRenderer& renderer) {
  const Rect first = headingActionRect(renderer);
#if ORBITINK_UI_DENSITY_HIGH
  // The icons are 68 px apart, closer than their boxes: this one ends over the first one's edge.
  constexpr int step = 68;
  return Rect{first.x + first.width - 2 * step, first.y, step, kAction};
#else
  // The icons are 58 px apart: the box ends just after its own, over the first one's edge.
  constexpr int step = 58;
  return Rect{first.x - step, first.y, first.width, kAction};
#endif
}

void drawScrollRail(const GfxRenderer& renderer, const int top, const int height, const int thumb, const int offset) {
  constexpr int kRailWidth = 2, kThumbWidth = 4, kRailInset = 14, kRailBottom = 9, kArrow = 5;
  const int trackHeight = height - kRailBottom;
  const int thumbHeight = std::clamp(thumb, std::min(r3(24), trackHeight), trackHeight);
  const int thumbTop = top + std::clamp(offset, 0, trackHeight - thumbHeight);
  // Inside the viewable area: a wide screen calibration hides a border at the edge.
  int insets[4]{};
  renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
  const int x = renderer.getScreenWidth() - std::max(kRailInset, insets[1] + 5);
  const int visibleRight = renderer.getScreenWidth() - insets[1];
  renderer.fillRect(x, top, kRailWidth, trackHeight);
  renderer.toneInk(x, top, kRailWidth, trackHeight, kToneRule);
  renderer.fillRect(x - 1, thumbTop, kThumbWidth, thumbHeight);
  const bool atEnd = thumbTop + thumbHeight >= top + trackHeight;
  const int tip = top + trackHeight + (atEnd ? kArrow + 1 : 2 * kArrow + 6);
  for (int i = 0; i <= kArrow; i++) {
    const int y = atEnd ? tip + i : tip - i;
    renderer.fillRect(x - i, y, 2, 2);
    renderer.fillRect(x + i, y, std::min(2, visibleRight - (x + i)), 2);
  }
}

Rect headingBackRect() { return Rect{kMargin, kHeaderActionY, kAction, kAction}; }

int bookTitleFont(const GfxRenderer& renderer, const char* title, const int fallback) {
#if ORBITINK_UI_DENSITY_HIGH
  if (title && display_charset::fits(title)) return OrbitInkType::bookTitle();
#endif
  return renderer.filenameFontId(fallback);
}

int headingFont(const GfxRenderer& renderer, const char* title, const int width) {
  // The heading role is Latin only: a title with any other character falls back to the display
  // role, then to UI_12 bold (international book and series names).
  if (!display_charset::fits(title)) return valueFont(renderer, DISPLAY_FONT_ID, title, width);
  if (width <= 0 || renderer.getTextWidth(SERIF_FONT_ID, title, EpdFontFamily::BOLD) <= width) return SERIF_FONT_ID;
  // Then the smaller title role, before a title is cut.
  return TITLE_FONT_ID;
}

#if ORBITINK_UI_DENSITY_HIGH
namespace {
constexpr int kBackTitleStep = 56;

int headerTitleWidth(const GfxRenderer& renderer, const bool back, const int actions) {
  const int left = back ? kTitleAfterBackX : kMargin;
  const int right = renderer.getScreenWidth() - kMargin - (actions ? actions * 68 + 8 : 0);
  return right - left;
}

int headerTitleFont(const GfxRenderer& renderer, const char* title, const bool back, const int width) {
  if (!back && renderer.getTextWidth(OrbitInkType::pageTitle(), title) <= width) return OrbitInkType::pageTitle();
  return OrbitInkType::backTitle();
}
}  // namespace

int headerIconY(bool) { return kHeaderIconY; }

void drawTitle(const GfxRenderer& renderer, const char* title, const int left, const int width, const bool back, bool) {
  int font = back ? OrbitInkType::backTitle() : OrbitInkType::pageTitle();
  // The smaller heading, then the section title's size, before a title is cut.
  if (!back && renderer.getTextWidth(font, title) > width) font = OrbitInkType::backTitle();
  if (renderer.getTextWidth(font, title) > width) font = OrbitInkType::sectionTitle();
  drawText(renderer, font, Rect{left, kTitleTop, width, kTitleHeight}, back ? kBackTitleBaseline : kTitleBaseline,
           title);
}

int headerExtraHeight(const GfxRenderer& renderer, const char* title, const int actions) {
  return renderer.getTextWidth(OrbitInkType::backTitle(), title) > headerTitleWidth(renderer, true, actions) ? 25 : 0;
}

void drawHeader(const GfxRenderer& renderer, const char* title, const bool back, const freeink::Icon* action,
                const freeink::Icon* secondAction) {
  const int actions = (action ? 1 : 0) + (secondAction ? 1 : 0);
  const int width = headerTitleWidth(renderer, back, actions);
  const Rect box{back ? kTitleAfterBackX : kMargin, kTitleTop, width, kTitleHeight};
  const int font = headerTitleFont(renderer, title, back, width);
  int iconY = kHeaderIconY;
  if (back && renderer.getTextWidth(font, title) > width) {
    // A title too long for one line takes two, and the arrow the middle of both.
    drawWrapped(renderer, font, box, 102, kBackTitleStep, title, 2);
    iconY = 101;
  } else {
    drawText(renderer, font, box, back ? kBackTitleBaseline : kTitleBaseline, title);
  }
  if (back) drawLucideIcon(renderer, ORBITINK_ICON(back), kHeaderBackIconX, iconY);
  if (action) drawHeaderActionIcon(renderer, headingActionRect(renderer), *action);
  if (action && secondAction) drawHeaderActionIcon(renderer, headingSecondActionRect(renderer), *secondAction);
}

void drawBackHeader(const GfxRenderer& renderer, const char* title) { drawHeader(renderer, title, true); }
#else
namespace {
constexpr int kBackTitleFirst = 82;  // a title of two lines beside its back arrow
constexpr int kBackTitleStep = 41;
constexpr int kBackTitleIconDrop = 11;

bool backTitleTakesTwoLines(const GfxRenderer& renderer, const char* title) {
  return display_charset::fits(title) && renderer.getTextWidth(SERIF_FONT_ID, title, EpdFontFamily::BOLD) >
                                             renderer.getScreenWidth() - kMargin - kTitleAfterBackX;
}
}  // namespace

int headerIconY(const bool action) { return kHeaderIconY - (action ? 0 : kNoActionLift); }

void drawTitle(const GfxRenderer& renderer, const char* title, const int left, const int width, const bool back,
               const bool action) {
  const int font = headingFont(renderer, title, width);
  const int lift = action ? 0 : back ? kNoActionLift : 2 * kNoActionLift;
  drawText(renderer, font, Rect{left, kTitleTop, width, kTitleHeight}, kTitleBaseline - lift, title, Align::Start,
           font == DISPLAY_FONT_ID ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
}

int headerExtraHeight(const GfxRenderer& renderer, const char* title, int) {
  return backTitleTakesTwoLines(renderer, title) ? 27 : 0;
}

void drawBackHeader(const GfxRenderer& renderer, const char* title) {
  if (!backTitleTakesTwoLines(renderer, title)) {
    drawHeader(renderer, title, true);
    return;
  }
  const int width = renderer.getScreenWidth() - kMargin - kTitleAfterBackX;
  drawWrapped(renderer, SERIF_FONT_ID, Rect{kTitleAfterBackX, kTitleTop, width, kTitleHeight}, kBackTitleFirst,
              kBackTitleStep, title, 2, Align::Start, EpdFontFamily::BOLD);
  drawLucideIcon(renderer, ORBITINK_ICON(back), kHeaderBackIconX, kHeaderIconY + kBackTitleIconDrop);
}

void drawHeader(const GfxRenderer& renderer, const char* title, const bool back, const freeink::Icon* action,
                const freeink::Icon* secondAction) {
  // Title box y 52, 56 high, baseline 91; back arrow (34, 67) in a 76 x 76 box from (24, 44),
  // the title then from x 95; actions in 76 x 76 boxes from the right margin, their 26/32 px
  // icons against it (496 and 420 on the A4).
  const int screenWidth = renderer.getScreenWidth();
  const int left = back ? kTitleAfterBackX : kMargin;
  // Alone on its line, a title may run a little into the right margin rather than be cut.
  int right = screenWidth - r3(20);
  // Up to the icon beside it, not to that icon's wider touch area.
  const freeink::Icon* beside = secondAction ? secondAction : action;
  if (action) {
    const Rect box = secondAction ? headingSecondActionRect(renderer) : headingActionRect(renderer);
    right = box.x + box.width - kHeaderActionInset - beside->w - r3(10);
  }
  const int width = right - left;
  drawTitle(renderer, title, left, width, back, action != nullptr);
  if (back) drawLucideIcon(renderer, ORBITINK_ICON(back), kHeaderBackIconX, headerIconY(action != nullptr));
  if (action) drawHeaderActionIcon(renderer, headingActionRect(renderer), *action);
  if (action && secondAction) drawHeaderActionIcon(renderer, headingSecondActionRect(renderer), *secondAction);
}
#endif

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

namespace {
// The empty state from its symbol's top: the heading's first baseline and step, the text's
// after the heading's last one, then the button after the text's last one.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kEmptyHeadingBase = 101, kEmptyHeadingStep = 42, kEmptyTextGap = 60, kEmptyTextStep = 31,
              kEmptyButtonGap = 32, kEmptyButton = 66, kEmptyActionGap = 16;
#else
constexpr int kEmptyHeadingBase = 74, kEmptyHeadingStep = 32, kEmptyTextGap = 38, kEmptyTextStep = 21,
              kEmptyButtonGap = 17, kEmptyButton = 59, kEmptyActionGap = 8;
#endif
constexpr int kEmptyHeadingLines = 2;
constexpr int kEmptyTextLines = 4;

int emptyHeadingFont(const char* heading) {
#if ORBITINK_UI_DENSITY_HIGH
  return OrbitInkType::dialogTitle();
#else
  return display_charset::fits(heading) ? TITLE_FONT_ID : UI_12_FONT_ID;
#endif
}

int emptyTextBase(const GfxRenderer& renderer, const int top, const char* heading) {
  const auto lines = renderer.wrappedText(emptyHeadingFont(heading), heading, renderer.getScreenWidth() - 2 * kMargin,
                                          kEmptyHeadingLines, EpdFontFamily::BOLD);
  return top + kEmptyHeadingBase + (std::max<int>(1, lines.size()) - 1) * kEmptyHeadingStep + kEmptyTextGap;
}

void drawEmptyAction(const GfxRenderer& renderer, const Rect& button, const char* label, const bool primary) {
#if ORBITINK_UI_DENSITY_HIGH
  if (primary) {
    renderer.fillRoundedRect(button.x, button.y, button.width, button.height, kOutlineRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(button.x, button.y, button.width, button.height, kFrame, kOutlineRadius, true);
    toneOutline(renderer, button, kOutlineRadius);
  }
  drawButtonFace(renderer, button, label, nullptr, false, !primary, OrbitInkType::strong());
#else
  drawButton(renderer, button, label, primary);
#endif
}
}  // namespace

Rect emptyStateButtonRect(const GfxRenderer& renderer, const int top, const char* heading, const char* explanation) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const auto lines = renderer.wrappedText(OrbitInkType::meta(), explanation, width, kEmptyTextLines);
  const int last = emptyTextBase(renderer, top, heading) + (std::max<int>(1, lines.size()) - 1) * kEmptyTextStep;
  return Rect{kMargin, last + kEmptyButtonGap, width, kEmptyButton};
}

Rect drawEmptyState(const GfxRenderer& renderer, const int top, const freeink::Icon& icon, const char* heading,
                    const char* explanation, const char* action, const char* secondary, Rect* secondaryRect) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  drawLucideIcon(renderer, icon, kMargin, top);
  drawWrapped(renderer, emptyHeadingFont(heading), Rect{kMargin, top, width, kEmptyHeadingBase},
              top + kEmptyHeadingBase, kEmptyHeadingStep, heading, kEmptyHeadingLines, Align::Start,
              EpdFontFamily::BOLD);
  const int textBase = emptyTextBase(renderer, top, heading);
  drawWrapped(renderer, OrbitInkType::meta(), Rect{kMargin, textBase, width, kEmptyTextLines * kEmptyTextStep},
              textBase, kEmptyTextStep, explanation, kEmptyTextLines);
  if (secondaryRect) *secondaryRect = Rect{0, 0, 0, 0};
  if (!action || !action[0]) return Rect{0, 0, 0, 0};
  const Rect button = emptyStateButtonRect(renderer, top, heading, explanation);
  drawEmptyAction(renderer, button, action, true);
  if (secondary && secondary[0]) {
    const Rect second{kMargin, button.y + button.height + kEmptyActionGap, width, button.height};
    drawEmptyAction(renderer, second, secondary, false);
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
