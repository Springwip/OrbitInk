#include "components/DownloadPage.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/OrbitInkFormat.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace DownloadPage {
using namespace OrbitInkTokens;

namespace {
OrbitInkFormat::ByteUnits byteUnits() {
  return {tr(STR_UNIT_MEGABYTES), tr(STR_UNIT_KILOBYTES), OrbitInkFormat::decimalSeparator(I18N.getCode())};
}
bool tapped(const MappedInputManager& input, const Rect& rect) {
  return input.wasTapInRect(rect.x, rect.y, rect.width, rect.height);
}
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kBandInset = 18;
constexpr int kBandColumn = 414;  // what is fetched and the figures, from the band's left
constexpr int kStateBase = 65, kStateStep = 41;
#else
constexpr int kStateBase = 136, kNameBase = 174, kBarTop = 192, kFigureBase = 227;
#endif
}  // namespace

Rect band(const GfxRenderer& renderer) { return Rect{kMargin, 164, renderer.getScreenWidth() - 2 * kMargin, 252}; }

Rect cancelRect(const GfxRenderer& renderer) {
#if ORBITINK_UI_DENSITY_HIGH
  const Rect area = band(renderer);
  return Rect{area.x, area.y + 164, kBandColumn, 72};
#else
  return Rect{kMargin, 244, renderer.getScreenWidth() - 2 * kMargin, 59};
#endif
}

void draw(const GfxRenderer& renderer, const Content& content) {
  const Rect cancel = cancelRect(renderer);
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, content.heading, true);
  char figure[16] = "";
  int permille = 0;
  if (content.total > 0) {
    permille = static_cast<int>(std::min<uint64_t>(content.done * 1000 / content.total, 1000));
    snprintf(figure, sizeof(figure), tr(STR_MENU_PERCENT_FORMAT), permille / 10);
  }
#if ORBITINK_UI_DENSITY_HIGH
  const Rect area = band(renderer);
  const freeink::Icon& icon = ORBITINK_ICON(download);
  const int stateX = area.x + kBandInset + icon.w + 13;
  const int columnX = area.x + kBandColumn;
  const int note = OrbitInkType::note();
  const Rect column{columnX, area.y, area.x + area.width - kBandInset - columnX, area.height};
  OrbitInkUi::fadeSurface(renderer, area, 105, kSurface, 0, 88, kButtonRadius);
  drawLucideIcon(renderer, icon, area.x + kBandInset, area.y + 48);
  OrbitInkUi::drawWrapped(renderer, OrbitInkType::sectionTitle(),
                          Rect{stateX, area.y, columnX - 14 - stateX, 2 * kStateStep}, area.y + kStateBase, kStateStep,
                          content.state, 2);
  OrbitInkUi::drawWrapped(renderer, note, column, area.y + 75, 28, content.name, 2);
  OrbitInkUi::drawText(renderer, note, column, area.y + 147, figure);
  OrbitInkUi::drawText(renderer, note, column, area.y + 175, content.detail);
  OrbitInkUi::drawArrowLink(
      renderer, OrbitInkType::link(), Rect{area.x + kBandInset, cancel.y, cancel.width - kBandInset, cancel.height},
      OrbitInkUi::middleBaseline(renderer, OrbitInkType::link(), cancel.y, cancel.height), tr(STR_CANCEL));
#else
  const Rect line{kMargin, kStateBase, cancel.width, 28};
  OrbitInkUi::drawText(renderer, TITLE_FONT_ID, line, kStateBase, content.state, OrbitInkUi::Align::Start,
                       EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, kNameBase, content.name);
  if (content.total > 0) OrbitInkUi::drawProgress(renderer, Rect{kMargin, kBarTop, cancel.width, kTrack}, permille);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, kFigureBase, figure);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, line, kFigureBase, content.detail, OrbitInkUi::Align::End);
  OrbitInkUi::drawButton(renderer, cancel, tr(STR_CANCEL), false);
#endif
}

void presentTask(const GfxRenderer& renderer, ScreenTransitionRefresh& transition, const uint8_t screenState,
                 const bool busy) {
  const auto mode = transition.modeFor(screenState);
  if (busy && mode == HalDisplay::FAST_REFRESH) {
    renderer.displayProgressFrame();
  } else {
    renderer.displayBuffer(mode);
  }
}

bool cancelTapped(const MappedInputManager& input, const GfxRenderer& renderer) {
  return tapped(input, cancelRect(renderer)) || tapped(input, OrbitInkUi::headingBackRect());
}

void sizeText(const uint64_t bytes, char* out, const size_t size) {
  OrbitInkFormat::byteSize(bytes, byteUnits(), out, size);
}

void sizesText(const uint64_t done, const uint64_t total, char* out, const size_t size) {
  OrbitInkFormat::byteSizes(done, total, byteUnits(), out, size);
}
}  // namespace DownloadPage
