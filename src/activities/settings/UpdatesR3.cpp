#include "UpdatesR3.h"

#include <AppVersion.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace UpdatesR3 {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// Rows from y 137, one every 98 reference px (rule at +83); buttons 504 x 76 every 88 px from
// 334: check, install from the SD card, previous version (Retry at 424 under the two-line
// failure at 332); the rollback note from 608. The previous version has its button only: a row
// beside it could say nothing until the other slot is read.
constexpr int kRowTop[] = {137, 235};
constexpr int kCheckTop = 334;
constexpr int kSdTop = 422;
constexpr int kRollbackTop = 510;
constexpr int kNoteTop = 608;
constexpr int kErrorTop = 332;
constexpr int kRetryTop = 424;

// The version without the build's device suffix ("0.1.0-alpha.1-eego_a4" reads
// "0.1.0-alpha.1"): the screen is on that device, and the suffix pushed the number past
// its column. OTA comparisons keep using AppVersion::version().
void displayVersion(char* out, const size_t size) {
  snprintf(out, size, "%s", AppVersion::version());
  static constexpr char kSuffix[] = "-" ORBITINK_FIRMWARE_DEVICE_TYPE;
  const size_t length = strlen(out);
  const size_t suffix = sizeof(kSuffix) - 1;
  if (length > suffix && strcmp(out + length - suffix, kSuffix) == 0) out[length - suffix] = '\0';
}

// What the chosen channel offers, under its name.
const char* channelHint() {
  return SETTINGS.otaIncludePrereleases == CrossPointSettings::UPDATE_CHANNEL_BETA ? tr(STR_UPDATE_CHANNEL_BETA_HINT)
                                                                                   : tr(STR_UPDATE_CHANNEL_STABLE_HINT);
}

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

Rect rowRect(const GfxRenderer& renderer, const int row) {
  return Rect{kMargin, r3(kRowTop[row]) - r3(10), renderer.getScreenWidth() - 2 * kMargin, r3(98)};
}

Rect buttonRect(const GfxRenderer& renderer, const int top) {
  return Rect{kMargin, r3(top), renderer.getScreenWidth() - 2 * kMargin, r3Span(top, 76)};
}

void drawRow(const GfxRenderer& renderer, const int row, const freeink::Icon& icon, const char* title,
             const char* subtitle, const char* value, const bool opens) {
  const int width = renderer.getScreenWidth();
  const int ref = kRowTop[row];
  const int top = r3(ref);
  const auto at = [top, ref](const int reference) { return top + r3(reference) - r3(ref); };
  drawLucideIcon(renderer, icon, r3(28), at(ref + 27));
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(70), top, r3(330), r3Span(ref, 33)}, at(ref + 24), title,
                       Align::Start, EpdFontFamily::BOLD);
  // The value keeps the right column and may reach left over the subtitle's end: the
  // subtitle then stops short of it instead of running under it.
  // A row that opens something ends with the chevron of the Settings rows.
  int valueRight = width - kMargin;
  if (opens) {
    const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
    drawLucideIcon(renderer, chevron, valueRight - chevron.w, at(ref + 40) - chevron.h / 2);
    valueRight -= chevron.w + r3(8);
  }
  const int valueWidth = std::min(r3(200), renderer.getTextWidth(UI_10_FONT_ID, value, EpdFontFamily::BOLD));
  const int subtitleWidth = std::max(r3(80), std::min(r3(330), valueRight - valueWidth - r3(12) - r3(70)));
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{r3(70), at(ref + 35), subtitleWidth, r3Span(ref + 35, 45)},
                       at(ref + 61), subtitle);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{valueRight - r3(200), top, r3(200), r3Span(ref, 80)}, at(ref + 46),
                       value, Align::End, EpdFontFamily::BOLD);
  OrbitInkUi::drawRule(renderer, kMargin, at(ref + 83), width - 2 * kMargin);
}

void drawIconButton(const GfxRenderer& renderer, const Rect& rect, const freeink::Icon& icon, const char* label,
                    const bool primary) {
  if (primary) {
    renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, kButtonRadius, Color::Black);
  } else {
    renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, kFrame, kButtonRadius, true);
  }
  drawLucideIcon(renderer, icon, rect.x + r3(14), rect.y + r3(25), !primary);
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                       Rect{rect.x + r3(48), rect.y, rect.width - r3(48) - r3(10), rect.height}, rect.y + r3(44), label,
                       Align::Start, EpdFontFamily::BOLD, !primary);
}
}  // namespace

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void draw(const GfxRenderer& renderer, const char* channel, const char* error, const Hit focus) {
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{r3(104), kTitleTop, width - r3(104) - kMargin, kTitleHeight},
                       r3(91), tr(STR_UPDATES_R3_TITLE), Align::Start, EpdFontFamily::BOLD);

  char installed[48];
  snprintf(installed, sizeof(installed), "OrbitInk · %s", AppVersion::gitSha());
  char version[40];
  displayVersion(version, sizeof(version));
  drawRow(renderer, 0, ORBITINK_ICON(info), tr(STR_UPDATES_R3_INSTALLED), installed, version, !error);
  drawRow(renderer, 1, ORBITINK_ICON(update), tr(STR_UPDATES_R3_CHANNEL), channelHint(), channel, !error);

  if (error) {
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID,
                            Rect{kMargin, r3(kErrorTop), width - 2 * kMargin, r3Span(kErrorTop, 76)}, r3(461), r3(28),
                            error, 2, Align::Start, EpdFontFamily::BOLD);
    drawIconButton(renderer, buttonRect(renderer, kRetryTop), ORBITINK_ICON(refresh), tr(STR_UPDATES_R3_RETRY), true);
    return;
  }
  drawIconButton(renderer, buttonRect(renderer, kCheckTop), ORBITINK_ICON(update), tr(STR_UPDATES_R3_CHECK), true);
  // Installing a file from the card is an action of its own, whatever the channel.
  drawIconButton(renderer, buttonRect(renderer, kSdTop), ORBITINK_ICON(storage), tr(STR_SD_FIRMWARE_UPDATE), false);
  drawIconButton(renderer, buttonRect(renderer, kRollbackTop), ORBITINK_ICON(rollback), tr(STR_UPDATES_R3_PREVIOUS),
                 false);
  OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID,
                          Rect{kMargin, r3(kNoteTop), width - 2 * kMargin, r3Span(kNoteTop, 84)}, r3(653), r3(26),
                          tr(STR_UPDATES_R3_NOTE), 3);

  switch (focus) {
    case Hit::Installed:
      OrbitInkUi::drawFocus(renderer, rowRect(renderer, 0));
      break;
    case Hit::Channel:
      OrbitInkUi::drawFocus(renderer, rowRect(renderer, 1));
      break;
    case Hit::Check:
      OrbitInkUi::drawFocus(renderer, buttonRect(renderer, kCheckTop), true);
      break;
    case Hit::SdInstall:
      OrbitInkUi::drawFocus(renderer, buttonRect(renderer, kSdTop));
      break;
    case Hit::Rollback:
      OrbitInkUi::drawFocus(renderer, buttonRect(renderer, kRollbackTop));
      break;
    default:
      break;
  }
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const bool error) {
  if (inside(Rect{r3(24), r3(48), r3Span(24, 76), r3Span(48, 76)}, x, y)) return Hit::Back;
  if (!error && inside(rowRect(renderer, 0), x, y)) return Hit::Installed;
  if (inside(rowRect(renderer, 1), x, y)) return Hit::Channel;
  if (error) return inside(buttonRect(renderer, kRetryTop), x, y) ? Hit::Retry : Hit::None;
  if (inside(buttonRect(renderer, kCheckTop), x, y)) return Hit::Check;
  if (inside(buttonRect(renderer, kSdTop), x, y)) return Hit::SdInstall;
  if (inside(buttonRect(renderer, kRollbackTop), x, y)) return Hit::Rollback;
  return Hit::None;
}
}  // namespace UpdatesR3
