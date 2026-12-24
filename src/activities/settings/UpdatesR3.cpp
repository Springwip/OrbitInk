#include "UpdatesR3.h"

#include <AppVersion.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace UpdatesR3 {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

namespace {
// Interface v10. The A4: a small version line under the title, then rows of 74 px; the Metalio:
// the installed version as a title of its own, then rows of 83 px. After a failure, its text and
// Retry take the rows' place.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kRowsTop = 317;
constexpr int kRowStep = 83;
#else
constexpr int kRowsTop = 134;
constexpr int kRowStep = 74;
#endif
constexpr int kErrorLine = r3(28);
constexpr int kRetryTop = kRowsTop + r3(92);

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

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

Rect rowRect(const GfxRenderer& renderer, const int row) {
  return Rect{kMargin, kRowsTop + row * kRowStep, renderer.getScreenWidth() - 2 * kMargin, kRowStep};
}

Rect retryRect(const GfxRenderer& renderer) {
  return Rect{kMargin, kRetryTop, renderer.getScreenWidth() - 2 * kMargin, r3(59)};
}

MenuPage::Row rowFor(const Hit entry, const char* channel) {
  MenuPage::Row row;
  row.strongValue = false;
  switch (entry) {
    case Hit::Channel:
      row.icon = &ORBITINK_ICON(update);
      row.label = tr(STR_UPDATES_R3_CHANNEL);
      row.value = channel;
      break;
    case Hit::Check:
      row.icon = &ORBITINK_ICON(update);
      row.label = tr(STR_UPDATES_R3_CHECK);
      break;
    case Hit::SdInstall:
      row.icon = &ORBITINK_ICON(storage);
      row.label = tr(STR_SD_FIRMWARE_UPDATE);
      break;
    case Hit::Notes:
      row.icon = &ORBITINK_ICON(info);
      row.label = tr(STR_RELEASE_NOTES);
      break;
    default:
      row.icon = &ORBITINK_ICON(rollback);
      row.label = tr(STR_UPDATES_R3_PREVIOUS);
      break;
  }
  return row;
}

void drawVersion(const GfxRenderer& renderer) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  char version[40];
  displayVersion(version, sizeof(version));
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kInset = 22;
  OrbitInkUi::drawCaps(renderer, SMALL_FONT_ID, Rect{kMargin + kInset, 192, width - 2 * kInset, 26}, 211,
                       tr(STR_UPDATES_R3_INSTALLED), 1, Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, TITLE_FONT_ID, Rect{kMargin + kInset, 224, width - 2 * kInset, 51}, 263, version,
                       Align::Start, EpdFontFamily::BOLD);
#else
  char line[64];
  snprintf(line, sizeof(line), "OrbitInk \xC2\xB7 %s", version);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 113, width, 20}, 129, line);
#endif
}
}  // namespace

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void draw(const GfxRenderer& renderer, const char* channel, const char* error, const Hit focus) {
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_UPDATES_R3_TITLE), true);
  drawVersion(renderer);
  if (error) {
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID,
                            Rect{kMargin, kRowsTop, renderer.getScreenWidth() - 2 * kMargin, 3 * kErrorLine},
                            kRowsTop + r3(24), kErrorLine, error, 3, Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawButton(renderer, retryRect(renderer), tr(STR_UPDATES_R3_RETRY), true, false,
                           &ORBITINK_ICON(refresh));
    return;
  }
  for (int row = 0; row < kEntryCount; row++)
    MenuPage::drawRow(renderer, rowRect(renderer, row), rowFor(kEntries[row], channel), kEntries[row] == focus);
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Settings);
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const bool error) {
  if (inside(OrbitInkUi::headingBackRect(), x, y)) return Hit::Back;
  if (error) return inside(retryRect(renderer), x, y) ? Hit::Retry : Hit::None;
  for (int row = 0; row < kEntryCount; row++)
    if (inside(rowRect(renderer, row), x, y)) return kEntries[row];
  return Hit::None;
}
}  // namespace UpdatesR3
