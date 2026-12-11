#include "OrphanCachesActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
TouchActionButtons::Layout touchActionLayout(const GfxRenderer& renderer) {
  auto& theme = UITheme::getInstance();
  const auto& metrics = theme.getMetrics();
  const Rect screen = theme.getScreenSafeArea(renderer, true, false);
  constexpr int buttonCount = 2;
  const int totalHeight = TouchActionButtons::kDefaultHeight * buttonCount + TouchActionButtons::kDefaultGap;
  const Rect container{screen.x + metrics.contentSidePadding,
                       screen.y + screen.height - metrics.verticalSpacing - totalHeight,
                       std::max(1, screen.width - metrics.contentSidePadding * 2), totalHeight};
  return TouchActionButtons::vertical(container, buttonCount);
}

// "12,3 Mio" / "456 Kio", with the language's decimal mark.
void formatSize(const uint64_t bytes, char* out, const size_t size) {
  char number[24];
  const char* unit;
  if (bytes >= 1024 * 1024) {
    const uint64_t tenths = (bytes * 10 + 512 * 1024) / (1024 * 1024);
    snprintf(number, sizeof(number), tr(STR_DIAG_TILE_DECIMAL_FORMAT), static_cast<unsigned>(tenths / 10),
             static_cast<unsigned>(tenths % 10));
    unit = tr(STR_UNIT_MIB);
  } else {
    snprintf(number, sizeof(number), "%u", static_cast<unsigned>((bytes + 1023) / 1024));
    unit = tr(STR_UNIT_KIB);
  }
  snprintf(out, size, "%s %s", number, unit);
}
}  // namespace

void OrphanCachesActivity::onEnter() {
  Activity::onEnter();
  runStep(State::Scanning);
}

// Shows the working screen, then scans or cleans on the main loop: both only read or
// remove files, a few seconds at most on a large card.
void OrphanCachesActivity::runStep(const State working) {
  {
    RenderLock lock(*this);
    state = working;
  }
  if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    LOG_ERR("ORPHAN", "Working screen not rendered; not touching the caches");
  }
  OrphanCaches::Summary result;
  const bool ok = working == State::Cleaning ? OrphanCaches::clean(result) : OrphanCaches::scan(result);
  {
    RenderLock lock(*this);
    summary = result;
    state = !ok ? State::Failed : working == State::Cleaning ? State::Done : State::Ready;
  }
  requestUpdate();
}

void OrphanCachesActivity::loop() {
  if (state == State::Scanning || state == State::Cleaning) return;
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (state != State::Ready || summary.books == 0) return;
  int x = 0;
  int y = 0;
  if (mappedInput.hasTouch() && mappedInput.wasScreenTouchDown(x, y)) {
    const int action = TouchActionButtons::indexAt(touchActionLayout(renderer), x, y);
    if (action == 0 || action == 1) mappedInput.suppressNextTouchTap();
    if (action == 0) runStep(State::Cleaning);
    if (action == 1) finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) runStep(State::Cleaning);
}

void OrphanCachesActivity::render(RenderLock&&) {
  const int pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_ORPHAN_CACHES), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_ORPHAN_CACHES));
  }

  char size[32];
  char line[96];
  switch (state) {
    case State::Scanning:
    case State::Cleaning:
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2,
                                state == State::Scanning ? tr(STR_ORPHAN_SCANNING) : tr(STR_ORPHAN_CLEANING));
      renderer.displayBuffer();
      return;
    case State::Failed:
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_CLEAR_CACHE_FAILED), true, EpdFontFamily::BOLD);
      break;
    case State::Done:
      formatSize(summary.bytes, size, sizeof(size));
      snprintf(line, sizeof(line), tr(STR_ORPHAN_DONE_FORMAT), size);
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 20, line, true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, tr(STR_ORPHAN_KEPT));
      if (summary.failed > 0) {
        snprintf(line, sizeof(line), "%u %s", static_cast<unsigned>(summary.failed), tr(STR_FAILED_LOWER));
        renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 40, line);
      }
      break;
    case State::Ready:
      if (summary.books == 0) {
        renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_ORPHAN_NONE), true, EpdFontFamily::BOLD);
        break;
      }
      formatSize(summary.bytes, size, sizeof(size));
      snprintf(line, sizeof(line), tr(STR_ORPHAN_FOUND_FORMAT), size);
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 70, line, true, EpdFontFamily::BOLD);
      snprintf(line, sizeof(line), tr(STR_ORPHAN_BOOKS_FORMAT), static_cast<unsigned>(summary.books));
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 40, line);
      renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 10, tr(STR_ORPHAN_KEPT));
      if (mappedInput.hasTouch()) {
        const char* labels[] = {tr(STR_ORPHAN_CLEAN), tr(STR_CANCEL)};
        TouchActionButtons::draw(renderer, touchActionLayout(renderer), labels, 0, -1, UI_10_FONT_ID);
      } else {
        const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), tr(STR_ORPHAN_CLEAN), "", "");
        GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      }
      renderer.displayBuffer();
      return;
  }
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
