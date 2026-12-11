#include "DictionaryIndexActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/Dictionary.h"
#include "util/TaskWatchdog.h"

namespace {
// How long "Dictionary ready" stays before the screen closes by itself.
constexpr unsigned long kDoneHoldMs = 1200;
// The bar redraws at most this often, and only for a 5 % step: each redraw is a panel
// refresh taken from the scan.
constexpr unsigned long kRedrawEveryMs = 1500;
}  // namespace

DictionaryIndexActivity::DictionaryIndexActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                 std::string basePath, std::string name)
    : Activity("DictionaryIndex", renderer, mappedInput), basePath(std::move(basePath)), name(std::move(name)) {}

void DictionaryIndexActivity::onEnter() {
  Activity::onEnter();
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
                                 mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
                                 TouchHeaderBackButton::wasTapped(mappedInput, renderer))) {
    finish();
  }
}

void DictionaryIndexActivity::onIndexProgress(void* ctx, const uint32_t done, const uint32_t total) {
  auto* self = static_cast<DictionaryIndexActivity*>(ctx);
  // The scan runs on this loop: keep its watchdog fed and its Back button read.
  resetTaskWatchdogIfSubscribed();
  self->mappedInput.update();
  if (self->mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      TouchHeaderBackButton::wasTapped(self->mappedInput, self->renderer)) {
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

void DictionaryIndexActivity::render(RenderLock&&) {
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
