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
#include "components/OrbitInkType.h"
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
// the installed version in a grey band, then rows of 83 px. The panel pushes the rows down.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kRowsTop = 317;
constexpr int kRowStep = 83;
constexpr int kPanelTop = 335;
constexpr int kPanelInset = 25;
constexpr int kPanelTitleBase = 54;
constexpr int kPanelTextGap = 51;
constexpr int kPanelTextStep = 31;
constexpr int kPanelFoot = 32;
constexpr int kNotesGap = 6;
constexpr int kNotesHeight = 65;
constexpr int kInstallHeight = 76;
constexpr int kInstallFoot = 25;
constexpr int kBusyTop = 317;
constexpr int kBusyHeight = 104;
constexpr int kBusyInset = 22;
constexpr int kBusyTitleBase = 57;
constexpr int kBusyBar = 79;
constexpr int kBusyNoteBase = 144;
#else
constexpr int kRowsTop = 134;
constexpr int kRowStep = 74;
constexpr int kPanelTop = 142;
constexpr int kPanelInset = 0;
constexpr int kPanelTitleBase = 28;
constexpr int kPanelTextGap = 26;
constexpr int kPanelTextStep = 21;
constexpr int kPanelFoot = 14;
constexpr int kInstallHeight = 59;
constexpr int kInstallFoot = 8;
constexpr int kBusyTop = 142;
constexpr int kBusyHeight = 52;
constexpr int kBusyInset = 0;
constexpr int kBusyTitleBase = 28;
constexpr int kBusyBar = 40;
constexpr int kBusyNoteBase = 78;
#endif
constexpr int kPanelTextLines = 3;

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

struct PanelRects {
  int textLines = 0;
  Rect frame;
  Rect notes;
  Rect install;
};
PanelRects panelRects(const GfxRenderer& renderer, const Panel& panel) {
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  PanelRects rects{0, Rect{}, Rect{}, Rect{}};
  if (panel.permille >= 0) {
    rects.frame = Rect{kMargin, kBusyTop, width, kBusyHeight};
    return rects;
  }
  int y = kPanelTop + kPanelTitleBase;
  const int left = kMargin + kPanelInset;
  if (panel.text && panel.text[0]) {
    rects.textLines = static_cast<int>(
        renderer.wrappedText(OrbitInkType::meta(), panel.text, width - 2 * kPanelInset, kPanelTextLines).size());
    y += kPanelTextGap + (std::max(1, rects.textLines) - 1) * kPanelTextStep;
  }
  if (panel.offer) {
#if ORBITINK_UI_DENSITY_HIGH
    // The notes' link on its line, then the action.
    const int linkWidth = OrbitInkUi::arrowLinkWidth(renderer, OrbitInkType::link(), tr(STR_UPDATES_R3_READ_NOTES));
    rects.notes = Rect{left, y + kNotesGap, linkWidth, kNotesHeight};
    const int labelWidth = renderer.getTextWidth(OrbitInkType::action(), tr(STR_UPDATES_R3_INSTALL));
    rects.install =
        Rect{left, rects.notes.y + kNotesHeight, labelWidth + ORBITINK_SMALL_ICON(download).w + 60, kInstallHeight};
#else
    rects.install = Rect{left, y + kPanelFoot, width, kInstallHeight};
#endif
    y = rects.install.y + kInstallHeight + kInstallFoot;
  } else {
    y += kPanelFoot;
  }
  rects.frame = Rect{kMargin, kPanelTop, width, y - kPanelTop};
  return rects;
}

int rowsTop(const GfxRenderer& renderer, const Panel* panel) {
  if (!panel) return kRowsTop;
  const Rect frame = panelRects(renderer, *panel).frame;
  return frame.y + frame.height;
}

Rect rowRect(const GfxRenderer& renderer, const int top, const int row) {
  return Rect{kMargin, top + row * kRowStep, renderer.getScreenWidth() - 2 * kMargin, kRowStep};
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
  const Rect band{kMargin, 171, width, 125};
  OrbitInkUi::fadeSurface(renderer, band, 105, kSurface, kSurfaceLight, 100, kButtonRadius);
  OrbitInkUi::drawCaps(renderer, OrbitInkType::kicker(), Rect{band.x + kInset, 192, width - 2 * kInset, 26}, 211,
                       tr(STR_UPDATES_R3_INSTALLED), 0);
  OrbitInkUi::drawText(renderer, uiFont(UiFace::Title660, 46, -20), Rect{band.x + kInset, 224, width - 2 * kInset, 51},
                       260, version);
#else
  char line[64];
  snprintf(line, sizeof(line), "OrbitInk \xC2\xB7 %s", version);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, 113, width, 20}, 129, line);
#endif
}

int titleFont(const bool busy) {
#if ORBITINK_UI_DENSITY_HIGH
  return busy ? OrbitInkType::sectionTitle() : OrbitInkType::dialogTitle();
#else
  (void)busy;
  return TITLE_FONT_ID;
#endif
}

void drawPanel(const GfxRenderer& renderer, const Panel& panel) {
  const PanelRects rects = panelRects(renderer, panel);
  const Rect& frame = rects.frame;
  const bool busy = panel.permille >= 0;
  if (busy) {
    OrbitInkUi::fadeSurface(renderer, frame, 108, kSurface, kSurfaceLight, 100, kButtonRadius);
    const Rect inner{frame.x + kBusyInset, frame.y, frame.width - 2 * kBusyInset, frame.height};
    OrbitInkUi::drawText(renderer, titleFont(true), inner, frame.y + kBusyTitleBase, panel.title, Align::Start,
                         EpdFontFamily::BOLD);
    OrbitInkUi::drawProgress(renderer, Rect{inner.x, frame.y + kBusyBar, inner.width, kTrack}, panel.permille);
    if (panel.text)
      OrbitInkUi::drawText(renderer, OrbitInkType::meta(), inner, frame.y + kBusyTitleBase, panel.text, Align::End);
    if (panel.note) OrbitInkUi::drawText(renderer, OrbitInkType::meta(), frame, frame.y + kBusyNoteBase, panel.note);
    return;
  }
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::fadeSurface(renderer, frame, 180, kSurfaceLight, kSurfaceLight, 100, kButtonRadius);
  renderer.drawRoundedRect(frame.x, frame.y, frame.width, frame.height, kFrame, kButtonRadius, true);
  OrbitInkUi::toneOutline(renderer, frame, kButtonRadius);
#else
  OrbitInkUi::drawRule(renderer, frame.x, frame.y + frame.height - kRule, frame.width);
#endif
  const Rect inner{frame.x + kPanelInset, frame.y, frame.width - 2 * kPanelInset, frame.height};
  OrbitInkUi::drawText(renderer, titleFont(false), inner, frame.y + kPanelTitleBase, panel.title, Align::Start,
                       EpdFontFamily::BOLD);
  if (rects.textLines > 0)
    OrbitInkUi::drawWrapped(renderer, OrbitInkType::meta(), inner, frame.y + kPanelTitleBase + kPanelTextGap,
                            kPanelTextStep, panel.text, kPanelTextLines);
  if (!panel.offer) return;
#if ORBITINK_UI_DENSITY_HIGH
  const int link = OrbitInkType::link();
  OrbitInkUi::drawArrowLink(renderer, link, rects.notes,
                            OrbitInkUi::middleBaseline(renderer, link, rects.notes.y, rects.notes.height),
                            tr(STR_UPDATES_R3_READ_NOTES));
#endif
  OrbitInkUi::drawButton(renderer, rects.install, tr(STR_UPDATES_R3_INSTALL), true, false,
                         &ORBITINK_SMALL_ICON(download), true);
}
}  // namespace

bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput) {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void draw(const GfxRenderer& renderer, const char* channel, const Panel* panel, const Hit focus, const bool rows) {
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_UPDATES_R3_TITLE), true);
  drawVersion(renderer);
  if (panel) drawPanel(renderer, *panel);
  if (!rows) return;
  const int top = rowsTop(renderer, panel);
  for (int row = 0; row < kEntryCount; row++)
    MenuPage::drawRow(renderer, rowRect(renderer, top, row), rowFor(kEntries[row], channel), kEntries[row] == focus);
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Settings);
}

void drawFinished(const GfxRenderer& renderer) {
  OrbitInkUi::drawBrandScreen(renderer, tr(STR_UPDATE_RESTARTING), tr(STR_UPDATE_COMPLETE));
}

Hit hitTest(const GfxRenderer& renderer, const int x, const int y, const Panel* panel) {
  if (inside(OrbitInkUi::headingBackRect(), x, y)) return Hit::Back;
  if (panel && panel->offer) {
    const PanelRects rects = panelRects(renderer, *panel);
    if (inside(rects.install, x, y)) return Hit::Install;
    if (inside(rects.notes, x, y)) return Hit::Notes;
  }
  const int top = rowsTop(renderer, panel);
  for (int row = 0; row < kEntryCount; row++)
    if (inside(rowRect(renderer, top, row), x, y)) return kEntries[row];
  return Hit::None;
}
}  // namespace UpdatesR3
