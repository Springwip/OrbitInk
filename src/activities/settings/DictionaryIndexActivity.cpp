#include "DictionaryIndexActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/Dictionary.h"
#include "util/TaskWatchdog.h"

namespace {
// How long "Dictionary ready" stays before the screen closes by itself.
constexpr unsigned long kDoneHoldMs = 1200;
// The bar redraws at most this often, and only for a 5 % step: each redraw is a panel
// refresh taken from the scan.
constexpr unsigned long kRedrawEveryMs = 1500;

using namespace OrbitInkTokens;
using OrbitInkUi::Align;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}
}  // namespace

DictionaryIndexActivity::DictionaryIndexActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                 std::string basePath, std::string name)
    : Activity("DictionaryIndex", renderer, mappedInput), basePath(std::move(basePath)), name(std::move(name)) {}

void DictionaryIndexActivity::onEnter() {
  Activity::onEnter();
  r3Layout = mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
             renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
  state = State::Starting;
  requestUpdate();
}

void DictionaryIndexActivity::loop() {
  if (state == State::Starting) {
    requestUpdateAndWait();
    run();
    return;
  }
  if (state == State::Done && millis() - finishedAtMs >= kDoneHoldMs) {
    finish();
    return;
  }
  if (state == State::Failed && (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
                                 mappedInput.wasReleased(MappedInputManager::Button::Confirm) || backTapped())) {
    finish();
  }
}

void DictionaryIndexActivity::onIndexProgress(void* ctx, const uint32_t done, const uint32_t total) {
  auto* self = static_cast<DictionaryIndexActivity*>(ctx);
  // The scan runs on this loop: keep its watchdog fed and its Back button read.
  resetTaskWatchdogIfSubscribed();
  self->mappedInput.update();
  if (self->mappedInput.wasReleased(MappedInputManager::Button::Back) || self->backTapped()) {
    self->cancelRequested = true;
  }
  const int percent = total > 0 ? static_cast<int>(static_cast<uint64_t>(done) * 100 / total) : 0;
  const unsigned long now = millis();
  self->done = done;
  self->total = total;
  if (self->renderedPercent < 0 ||
      (percent >= self->renderedPercent + 5 && now - self->lastRenderMs >= kRedrawEveryMs)) {
    self->renderedPercent = percent;
    self->lastRenderMs = now;
    self->requestUpdate(true);
  }
}

bool DictionaryIndexActivity::shouldCancel(void* ctx) {
  return static_cast<DictionaryIndexActivity*>(ctx)->cancelRequested;
}

void DictionaryIndexActivity::run() {
  {
    RenderLock lock(*this);
    state = State::Indexing;
  }
  requestUpdateAndWait();
  DictLookupCallbacks cbs;
  cbs.ctx = this;
  cbs.shouldCancel = &DictionaryIndexActivity::shouldCancel;
  cbs.onIndexProgress = &DictionaryIndexActivity::onIndexProgress;
  const unsigned long start = millis();
  const bool ready = Dictionary::prepareQuickIndexIn(basePath, cbs);
  LOG_INF("DICT", "Index at selection for %s: %s in %lu ms", basePath.c_str(),
          ready ? "ready" : (cancelRequested ? "stopped" : "failed"), millis() - start);
  if (cancelRequested) {
    // Nothing is lost: the first lookup builds what is missing.
    finish();
    return;
  }
  {
    RenderLock lock(*this);
    state = ready ? State::Done : State::Failed;
    finishedAtMs = millis();
  }
  requestUpdate();
}

Rect DictionaryIndexActivity::r3ButtonRect() const {
  // R3 index-cancel (76, 652, 400 x 76), kept 116 reference px above the bottom edge.
  return Rect{r3(76), renderer.getScreenHeight() - (r3(768) - r3(652)), r3Span(76, 400), r3Span(652, 76)};
}

bool DictionaryIndexActivity::backTapped() const {
  if (!r3Layout) return TouchHeaderBackButton::wasTapped(mappedInput, renderer);
  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return false;
  // The back arrow (24, 48, 76 x 76) and the Cancel (or Back) button.
  return inside(Rect{kMargin, r3(48), r3Span(24, 76), r3Span(48, 76)}, x, y) || inside(r3ButtonRect(), x, y);
}

void DictionaryIndexActivity::renderR3() {
  // R3 06-dictionary, indexing state: header, the dictionary as the source line, the 48 px
  // dictionary mark, the state, the percentage, the track, a detail line and Cancel.
  const int width = renderer.getScreenWidth();
  renderer.clearScreen();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{r3x(104), kTitleTop, width - r3x(104) - kMargin, kTitleHeight},
                       kTitleBaseline, tr(STR_DICTIONARY), Align::Start, EpdFontFamily::BOLD);
  const Rect line{kMargin, 0, width - 2 * kMargin, 0};
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{line.x, r3(132), line.width, r3Span(132, 35)}, r3(155),
                       name.c_str(), Align::Start, EpdFontFamily::BOLD);

  const auto& icon = ORBITINK_LARGE_ICON(dictionary);
  drawLucideIcon(renderer, icon, (width - icon.w) / 2, r3(225));

  const int percent =
      state == State::Done ? 100 : (total > 0 ? static_cast<int>(static_cast<uint64_t>(done) * 100 / total) : 0);
  const char* title = state == State::Done     ? tr(STR_DICT_INDEX_READY)
                      : state == State::Failed ? tr(STR_DICT_INDEX_FAILED)
                                               : tr(STR_DICT_INDEX_TITLE);
  OrbitInkUi::drawText(renderer, TITLE_FONT_ID, Rect{line.x, r3(294), line.width, r3Span(294, 54)}, r3(329), title,
                       Align::Center, EpdFontFamily::BOLD);
  if (state == State::Failed) {
    OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{line.x, r3(362), line.width, r3(160)}, r3(400), r3(36),
                            tr(STR_DICT_INDEX_FAILED_HINT), 4, Align::Center);
  } else {
    char value[8];
    snprintf(value, sizeof(value), "%d%%", std::clamp(percent, 0, 100));
    OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{line.x, r3(362), line.width, r3Span(362, 70)}, r3(413), value,
                         Align::Center, EpdFontFamily::BOLD);
    OrbitInkUi::drawProgress(renderer, Rect{r3(48), r3(448), r3Span(48, 456), kTrack},
                             std::clamp(percent, 0, 100) * 10);
    if (state != State::Done) {
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{line.x, r3(471), line.width, r3Span(471, 40)}, r3(497),
                           tr(STR_DICT_R3_INDEXING), Align::Center);
      // Stopping is safe: the first lookup finishes the index (lot 4d).
      OrbitInkUi::drawWrapped(renderer, UI_10_FONT_ID, Rect{line.x, r3(520), line.width, r3(110)}, r3(548), r3(28),
                              tr(STR_DICT_INDEX_HINT), 3, Align::Center);
    }
  }
  if (state != State::Done) {
    OrbitInkUi::drawButton(renderer, r3ButtonRect(), state == State::Failed ? tr(STR_BACK) : tr(STR_CANCEL), false);
  }
  renderer.displayBuffer();
}

void DictionaryIndexActivity::render(RenderLock&&) {
  if (r3Layout) {
    renderR3();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, TouchHeaderBackButton::headerRect(renderer, mappedInput), tr(STR_DICT_INDEX_TITLE));

  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int top = (pageHeight - lineHeight) / 2;
  const Rect textArea{metrics.contentSidePadding, 0, pageWidth - metrics.contentSidePadding * 2, pageHeight};
  int y = top - lineHeight - metrics.verticalSpacing;
  UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, name.c_str(), 2, true, EpdFontFamily::BOLD);
  y = top + metrics.verticalSpacing;

  switch (state) {
    case State::Starting:
    case State::Indexing: {
      const int percent = total > 0 ? static_cast<int>(static_cast<uint64_t>(done) * 100 / total) : 0;
      GUI.drawProgressBar(
          renderer,
          Rect{metrics.contentSidePadding, y, pageWidth - metrics.contentSidePadding * 2, metrics.progressBarHeight},
          static_cast<size_t>(std::clamp(percent, 0, 100)), 100);
      y += metrics.progressBarHeight + lineHeight + 2 * metrics.verticalSpacing;
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, tr(STR_DICT_INDEX_HINT), 3);
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_CANCEL)), "", "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      break;
    }
    case State::Done:
      renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_DICT_INDEX_READY), true, EpdFontFamily::BOLD);
      break;
    case State::Failed: {
      renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_DICT_INDEX_FAILED), true, EpdFontFamily::BOLD);
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y + lineHeight + metrics.verticalSpacing,
                                       tr(STR_DICT_INDEX_FAILED_HINT), 3);
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      break;
    }
  }
  renderer.displayBuffer();
}
