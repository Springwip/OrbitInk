#include "DictionaryLookupController.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdio>

#include "../activities/Activity.h"
#include "../activities/reader/DictionarySuggestionsActivity.h"
#include "CrossPointSettings.h"
#include "DictionaryLookupWorker.h"
#include "DictionaryRegistry.h"
#include "MappedInputManager.h"
#include "Memory.h"
#include "MemoryBudget.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/Dictionary.h"

DictionaryLookupController::DictionaryLookupController(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                       Activity& owner, const std::string& cachePath,
                                                       const bool allowCreateClipping)
    : renderer(renderer),
      mappedInput(mappedInput),
      owner(owner),
      cachePath(cachePath),
      allowCreateClipping_(allowCreateClipping),
      altFormUiTarget(makeUiTarget(renderer)),
      altFormUiApp(altFormUiTarget, altFormUiTarget.deviceContext()) {}

DictionaryLookupController::~DictionaryLookupController() { onExit(); }

namespace {
constexpr int kDictionarySwitchTouchHeight = 56;
constexpr size_t kDictionaryNotFoundTitleCapacity = 96;

void dictionaryNotFoundTitle(char (&title)[kDictionaryNotFoundTitleCapacity]) {
  snprintf(title, sizeof(title), "%s%s %s", tr(STR_DICTIONARY), tr(STR_LABEL_COLON), tr(STR_NOT_FOUND));
}

Rect dictionarySwitchTouchRect(const GfxRenderer& renderer) {
  const int buttonHintsHeight = UITheme::getButtonHintsReserve(renderer);
  return Rect{0, renderer.getScreenHeight() - buttonHintsHeight - kDictionarySwitchTouchHeight,
              renderer.getScreenWidth(), kDictionarySwitchTouchHeight};
}

void logDictionaryLookupTaskEnd() {
  MemoryBudget::logHeapShape("dict.lookup_done");
#if defined(ENABLE_SERIAL_LOG) && LOG_LEVEL >= 2
  LOG_DBG("HEAP", "stage=dict.lookup_stack highWater=%u", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
#endif
}

}  // namespace

void DictionaryLookupController::startLookup(const std::string& word, bool recordHistory, bool allowFallback) {
  allowFallback_ = allowFallback;
  searchingAltForms_ = false;
  hasAltForms_ = false;
  MemoryBudget::logHeapShape("dict.lookup_start");
  lookupWord = word;
  foundWord.clear();
  foundLocation = DictLocation{};
  lookupProgress = 0;
  indexDone = 0;
  indexTotal = 0;
  shownIndexPercent = -1;
  lookupDone = false;
  lookupCancelled = false;
  lookupCancelRequested = false;
  lookupReadError = false;
  lookupMatchedStem = false;
  recordHistory_ = recordHistory;
  state = LookupState::LookingUp;
  // CLEANUP: on Auto-only commit, delete only this line (gate below stays — it's the Auto check)
  if (lookupToastEnabled_ && shouldShowPopup()) {
    // Toast overlay: draw popup directly over whatever the user is currently viewing.
    // RenderLock serializes against the render task — without it, a prior requestUpdate()
    // (e.g. from navigation) may still be mid-refresh, and concurrent framebuffer / SPI
    // access from two tasks crashes the e-ink driver.
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_DICT_LOOKING_UP));  // refreshes the panel itself
  } else if (!lookupToastEnabled_) {
    owner.requestUpdate();
  }
  if (!DictionaryLookupWorker::instance().start(*this)) {
    showMemoryErrorAndReset();
  }
}

void DictionaryLookupController::startLookupAsSuggestion(const std::string& word) {
  nextIsSuggestion = true;
  startLookup(word);
}

void DictionaryLookupController::setNotFound() {
  state = LookupState::NotFound;
  // Cleared even when the R3 screen draws the result: the alt-form prompt may still be the
  // touch app's screen, and its buttons must not answer taps on the R3 screen.
  altFormUiReady = false;
  if (mappedInput.hasTouch() && !r3NotFoundApplies()) {
    applySharedUiTheme(altFormUiApp, altFormUiTarget);
    if (allowCreateClipping_) {
      altFormUiApp.setScreen(&DictionaryLookupController::altFormPromptScreen, this);
    }
  }
  owner.requestUpdate();
}

void DictionaryLookupController::onExit() {
  lookupCancelRequested = true;
  DictionaryLookupWorker::instance().waitForOwner(*this);
}

void DictionaryLookupController::requestBack() {
  if (state == LookupState::LookingUp) {
    lookupCancelRequested = true;
  } else if (state != LookupState::Idle) {
    state = LookupState::Idle;
    nextIsSuggestion = false;
  }
  owner.requestUpdate();
}

DictionaryLookupController::LookupEvent DictionaryLookupController::handleInput() {
  if (state == LookupState::LookingUp) {
    if (lookupDone) {
      state = LookupState::Idle;
      if (lookupCancelRequested || lookupCancelled) {
        nextIsSuggestion = false;
        return LookupEvent::Cancelled;
      }

      if (foundLocation.found) {
        foundWord = std::move(foundLocation.headword);
        if (nextIsSuggestion)
          foundStatus = FoundStatus::Suggestion;
        else if (searchingAltForms_)
          foundStatus = FoundStatus::AltForm;
        else
          foundStatus = lookupMatchedStem ? FoundStatus::Stem : FoundStatus::Direct;
        nextIsSuggestion = false;
        return LookupEvent::FoundDefinition;
      }

      // Try alt forms
      if (!searchingAltForms_ && hasAltForms_) {
        state = LookupState::AltFormPrompt;
        altFormUiReady = false;
        applySharedUiTheme(altFormUiApp, altFormUiTarget);
        altFormUiApp.setScreen(&DictionaryLookupController::altFormPromptScreen, this);
        owner.requestUpdate();
        return LookupEvent::None;
      }

      if (lookupReadError) {
        showReadError();
        return LookupEvent::None;
      }

      handleLookupFailed();
      return LookupEvent::None;
    }

    // Task still running — check for cancel
    if (!lookupCancelRequested && mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      lookupCancelRequested = true;
      owner.requestUpdate();
    }
    showIndexingProgress();
    return LookupEvent::None;
  }

  if (state == LookupState::AltFormPrompt) {
    freeink::ui::ActionId touchAction = freeink::ui::NO_ACTION;
    const bool headerTapped = TouchHeaderBackButton::wasTapped(mappedInput, renderer);
    if (altFormUiReady && mappedInput.hasTouch()) {
      const auto event = altFormUiApp.route(touchSnapshotFrom(mappedInput));
      if (altFormUiApp.invalidated()) owner.requestUpdate();
      touchAction = event.action;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) || touchAction == ACTION_ALT_FORM_YES) {
      searchingAltForms_ = true;
      lookupDone = false;
      state = LookupState::LookingUp;
      if (!DictionaryLookupWorker::instance().start(*this))
        showMemoryErrorAndReset();
      else
        owner.requestUpdate();
      return LookupEvent::None;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) || headerTapped ||
        touchAction == ACTION_ALT_FORM_NO) {
      state = LookupState::Idle;
      nextIsSuggestion = false;
      // Declining the optional alternate-form lookup completes this lookup.
      // The word-selection activity treats this the same as dismissing a
      // not-found result, so it returns to the reader instead of restoring
      // the selected word underneath the prompt.
      return LookupEvent::NotFoundDismissedBack;
    }
    if (allowCreateClipping_ && touchAction == ACTION_CREATE_CLIPPING) {
      state = LookupState::Idle;
      return LookupEvent::CreateClipping;
    }
    return LookupEvent::None;
  }

  if (state == LookupState::NotFound && r3NotFoundApplies()) {
    const LookupEvent tapped = handleR3NotFoundTap();
    if (tapped != LookupEvent::None) {
      state = LookupState::Idle;
      return tapped;
    }
  }
  if (state == LookupState::NotFound || state == LookupState::ReadError) {
    freeink::ui::ActionId touchAction = freeink::ui::NO_ACTION;
    const bool headerTapped = state == LookupState::NotFound && TouchHeaderBackButton::wasTapped(mappedInput, renderer);
    if (state == LookupState::NotFound && altFormUiReady && mappedInput.hasTouch() && !r3NotFoundApplies()) {
      const auto event = altFormUiApp.route(touchSnapshotFrom(mappedInput));
      if (altFormUiApp.invalidated()) owner.requestUpdate();
      touchAction = event.action;
    }
    if (state == LookupState::NotFound && allowCreateClipping_ && touchAction == ACTION_CREATE_CLIPPING) {
      state = LookupState::Idle;
      return LookupEvent::CreateClipping;
    }
    if (state == LookupState::NotFound && touchAction == ACTION_SWITCH_DICTIONARY) {
      state = LookupState::Idle;
      return LookupEvent::SwitchDictionary;
    }
    if (state == LookupState::ReadError) {
      int touchX = 0;
      int touchY = 0;
      const Rect switchRect = dictionarySwitchTouchRect(renderer);
      if (mappedInput.hasTouch() && mappedInput.wasScreenTapped(touchX, touchY) && touchX >= switchRect.x &&
          touchX < switchRect.x + switchRect.width && touchY >= switchRect.y &&
          touchY < switchRect.y + switchRect.height) {
        state = LookupState::Idle;
        return LookupEvent::SwitchDictionary;
      }
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      state = LookupState::Idle;
      return LookupEvent::SwitchDictionary;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      state = LookupState::Idle;
      return LookupEvent::NotFoundDismissedDone;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) || headerTapped) {
      state = LookupState::Idle;
      return LookupEvent::NotFoundDismissedBack;
    }
    return LookupEvent::None;
  }

  return LookupEvent::None;
}

void DictionaryLookupController::altFormPromptScreen(AltFormUiApp::ScreenType& screen, void* user) {
  static_cast<DictionaryLookupController*>(user)->buildAltFormPromptScreen(screen);
}

void DictionaryLookupController::buildAltFormPromptScreen(AltFormUiApp::ScreenType& screen) {
  if (!mappedInput.hasTouch()) return;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto& theme = screen.theme();
  const bool isAltForm = state == LookupState::AltFormPrompt;
  const uint8_t actionCount = isAltForm ? (allowCreateClipping_ ? 3 : 2) : (allowCreateClipping_ ? 2 : 0);
  const int16_t actionHeight = std::max<int16_t>(theme.rowHeight, kDictionarySwitchTouchHeight);
  const int16_t actionGap = theme.spaceMd;
  const int16_t actionBandHeight =
      actionCount == 0
          ? 0
          : static_cast<int16_t>(actionHeight * actionCount + actionGap * static_cast<int16_t>(actionCount - 1));
  // Keep the final action clear of the e-ink panel's bottom edge. The visible
  // button-hint strip is not enough margin on every touch device.
  screen.setContentMargin(
      freeink::ui::Insets{0, 0, static_cast<int16_t>(UITheme::getButtonHintsReserve(renderer) + theme.spaceLg), 0});
  const freeink::ui::Rect band = screen.takeBottom(actionBandHeight, theme.spaceLg);
  const int16_t inset = static_cast<int16_t>(metrics.contentSidePadding);
  const freeink::ui::Rect area{static_cast<int16_t>(band.x + inset), band.y,
                               std::max<int16_t>(1, static_cast<int16_t>(band.width - inset * 2)), band.height};

  freeink::ui::ButtonProps button;
  button.inputMask = freeink::ui::InputTouch;
  button.styles = freeink::ui::outlinedButtonStyles();
  button.text = theme.bodyText;
  button.text.align = freeink::ui::TextAlign::Center;
  button.minTouchSize = actionHeight;
  auto addButton = [&](const char* label, const freeink::ui::ActionId action, const bool bold, const int index) {
    button.label = label;
    button.action = action;
    button.text.bold = bold;
    screen.button(button, freeink::ui::Rect{area.x, static_cast<int16_t>(area.y + index * (actionHeight + actionGap)),
                                            area.width, actionHeight});
  };
  if (isAltForm) {
    addButton(tr(STR_YES), ACTION_ALT_FORM_YES, false, 0);
    addButton(tr(STR_NO), ACTION_ALT_FORM_NO, false, 1);
    if (allowCreateClipping_) addButton(tr(STR_SAVE_CLIPPING), ACTION_CREATE_CLIPPING, true, 2);
  } else if (allowCreateClipping_) {
    addButton(tr(STR_SWITCH_DICTIONARY), ACTION_SWITCH_DICTIONARY, false, 0);
    addButton(tr(STR_SAVE_CLIPPING), ACTION_CREATE_CLIPPING, false, 1);
  }
}

bool DictionaryLookupController::render() {
  const auto& metrics = UITheme::getInstance().getMetrics();

  if (state == LookupState::LookingUp) {
    // Popup is drawn inline as a toast in startLookup(); nothing to do from the render task.
    // Returning false lets the activity's normal render run (e.g. on cancel, the page repaints
    // which naturally wipes the toast overlay).
    return false;
  }

  if (state == LookupState::AltFormPrompt) {
    renderer.clearScreen();
    const int pageWidth = renderer.getScreenWidth();
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    if (mappedInput.hasTouchHardware()) {
      TouchHeaderBackButton::draw(renderer, altFormUiTarget, header, tr(STR_DICT_SEARCH_ALT_FORMS), true);
    } else {
      GUI.drawHeader(renderer, header, tr(STR_DICT_SEARCH_ALT_FORMS));
    }
    const int promptTop = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing;
    if (mappedInput.hasTouch()) {
      const int actionRows = allowCreateClipping_ ? 3 : 2;
      const auto& theme = altFormUiApp.theme();
      const int actionHeight = std::max<int>(theme.rowHeight, kDictionarySwitchTouchHeight);
      const int actionBandHeight = actionHeight * actionRows + theme.spaceMd * (actionRows - 1);
      const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - theme.spaceLg -
                         actionBandHeight - theme.spaceLg;
      freeink::ui::TextStyle phraseStyle = altFormUiApp.theme().bodyText;
      phraseStyle.align = freeink::ui::TextAlign::Center;
      phraseStyle.maxLines =
          static_cast<uint8_t>(std::max(1, (bottom - promptTop) / renderer.getLineHeight(UI_10_FONT_ID)));
      altFormUiTarget.text(
          freeink::ui::Rect{static_cast<int16_t>(metrics.contentSidePadding), static_cast<int16_t>(promptTop),
                            static_cast<int16_t>(std::max(1, pageWidth - metrics.contentSidePadding * 2)),
                            static_cast<int16_t>(std::max(1, bottom - promptTop))},
          lookupWord.c_str(), phraseStyle);
    } else {
      // Keep the original alternate-form baseline on button-only devices while
      // giving multi-word phrases the same wrapped full-screen treatment.
      const int y = promptTop + renderer.getLineHeight(UI_10_FONT_ID);
      const int bottom =
          renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
      const Rect textArea{metrics.contentSidePadding, y, std::max(1, pageWidth - metrics.contentSidePadding * 2),
                          std::max(1, bottom - y)};
      const int maxLines = std::max(1, textArea.height / renderer.getLineHeight(UI_10_FONT_ID));
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, lookupWord.c_str(), maxLines);
    }
    if (mappedInput.hasTouch()) {
      altFormUiReady = false;
      renderUiApp(altFormUiApp, altFormUiTarget);
      altFormUiReady = true;
    } else {
      const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_CONFIRM), "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    }
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  if (state == LookupState::NotFound && r3NotFoundApplies()) {
    renderR3NotFound();
    return true;
  }

  if (state == LookupState::NotFound) {
    renderer.clearScreen();
    const int pageWidth = renderer.getScreenWidth();
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    char title[kDictionaryNotFoundTitleCapacity];
    dictionaryNotFoundTitle(title);
    if (mappedInput.hasTouchHardware()) {
      TouchHeaderBackButton::draw(renderer, altFormUiTarget, header, title, true);
      const int y = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing;
      const auto& theme = altFormUiApp.theme();
      const int actionHeight = std::max<int>(theme.rowHeight, kDictionarySwitchTouchHeight);
      const int actionBandHeight = allowCreateClipping_ ? actionHeight * 2 + theme.spaceMd : 0;
      const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - theme.spaceLg -
                         actionBandHeight - (allowCreateClipping_ ? theme.spaceLg : 0);
      freeink::ui::TextStyle phraseStyle = altFormUiApp.theme().bodyText;
      phraseStyle.align = freeink::ui::TextAlign::Center;
      phraseStyle.maxLines = static_cast<uint8_t>(std::max(1, (bottom - y) / renderer.getLineHeight(UI_10_FONT_ID)));
      altFormUiTarget.text(
          freeink::ui::Rect{static_cast<int16_t>(metrics.contentSidePadding), static_cast<int16_t>(y),
                            static_cast<int16_t>(std::max(1, pageWidth - metrics.contentSidePadding * 2)),
                            static_cast<int16_t>(std::max(1, bottom - y))},
          lookupWord.c_str(), phraseStyle);
      if (allowCreateClipping_) {
        altFormUiReady = false;
        renderUiApp(altFormUiApp, altFormUiTarget);
        altFormUiReady = true;
      }
      const auto labels =
          mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_DONE), tr(STR_DICT_SWITCH), "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return true;
    }
    GUI.drawHeader(renderer, header, title);
    const int y = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing +
                  renderer.getLineHeight(UI_10_FONT_ID);
    const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
    const Rect textArea{metrics.contentSidePadding, y, std::max(1, pageWidth - metrics.contentSidePadding * 2),
                        std::max(1, bottom - y)};
    const int maxLines = std::max(1, textArea.height / renderer.getLineHeight(UI_10_FONT_ID));
    UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, y, lookupWord.c_str(), maxLines);
    const auto labels =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_DONE), tr(STR_DICT_SWITCH), "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  if (state == LookupState::ReadError) {
    GUI.drawPopup(renderer, tr(STR_DICT_READ_FAILED));
    if (mappedInput.hasTouch()) {
      const Rect switchRect = dictionarySwitchTouchRect(renderer);
      renderer.drawLine(switchRect.x, switchRect.y, switchRect.x + switchRect.width, switchRect.y, true);
      const char* label = tr(STR_SWITCH_DICTIONARY);
      const int labelX =
          switchRect.x + (switchRect.width - renderer.getTextWidth(UI_10_FONT_ID, label, EpdFontFamily::BOLD)) / 2;
      const int labelY = switchRect.y + (switchRect.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
      renderer.drawText(UI_10_FONT_ID, labelX, labelY, label, true, EpdFontFamily::BOLD);
    }
    const auto labels =
        mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_DONE), tr(STR_DICT_SWITCH), "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return true;
  }

  return false;
}

const char* DictionaryLookupController::getFailureMessage() const {
  if (state == LookupState::ReadError) return tr(STR_DICT_READ_FAILED);
  if (state == LookupState::NotFound) return tr(STR_NOT_FOUND);
  return "";
}

bool DictionaryLookupController::dismissFailureForDictionarySwitch() {
  if (!hasFailureFeedback()) return false;
  state = LookupState::Idle;
  return true;
}

bool DictionaryLookupController::handleMultiSelect(WordSelectNavigator& navigator) {
  std::string msPhrase;
  const auto msAction = navigator.handleMultiSelectInput(mappedInput, msPhrase);
  if (msAction == WordSelectNavigator::MultiSelectAction::None) return false;
  switch (msAction) {
    case WordSelectNavigator::MultiSelectAction::PhraseReady:
      lookupOrPopup(msPhrase, navigator.getLookupSelectionWordCount());
      return true;
    case WordSelectNavigator::MultiSelectAction::ExitedMultiSelect:
    case WordSelectNavigator::MultiSelectAction::EnteredMultiSelect:
      owner.requestUpdate();
      return true;
    default:
      return true;
  }
}

bool DictionaryLookupController::handleConfirmLookup(const WordSelectNavigator& navigator) {
  if (!mappedInput.wasReleased(MappedInputManager::Button::Confirm)) return false;
  const auto* sel = navigator.getSelected();
  if (!sel) return true;  // consumed input even if nothing selected
  lookupOrPopup(navigator.getLookup(*sel), navigator.getLookupSelectionWordCount());
  return true;
}

void DictionaryLookupController::lookupOrPopup(const std::string& rawWord, const size_t highlightedWordCount) {
  shouldOfferAltForms_ = highlightedWordCount <= 3;
  std::string cleaned = Dictionary::cleanWord(rawWord);
  if (cleaned.empty()) {
    showNoWordPopup();
  } else {
    startLookup(cleaned);
  }
}

void DictionaryLookupController::showMemoryErrorAndReset() {
  {
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_MEMORY_ERROR));
  }
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  state = LookupState::Idle;
  owner.requestUpdate();
}

void DictionaryLookupController::showNoWordPopup() {
  {
    // Serialize with render task — see comment in startLookup() for the race this prevents.
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_DICT_NO_WORD));
  }
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  owner.requestUpdate();
}

void DictionaryLookupController::handleLookupFailed() {
  auto similar = Dictionary::findSimilar(lookupWord, 6, cachePath.c_str());
  if (!similar.empty()) {
    auto sugActivity = makeUniqueNoThrow<DictionarySuggestionsActivity>(renderer, mappedInput, std::move(similar));
    if (!sugActivity) {
      LOG_ERR("DICT", "OOM: DictionarySuggestionsActivity");
      nextIsSuggestion = false;
      showMemoryErrorAndReset();
      return;
    }
    fullScreenChildWasShown_ = true;
    owner.startActivityForResult(std::move(sugActivity), [this](const ActivityResult& result) {
      if (result.isCancelled) {
        setNotFound();
        return;
      }
      const auto& wr = std::get<WordResult>(result.data);
      startLookupAsSuggestion(wr.word);
    });
    return;
  }
  nextIsSuggestion = false;
  setNotFound();
  // Record after setNotFound() so the popup's requestUpdate() has kicked the render task —
  // the SD write below overlaps the e-ink refresh on the main task.
  LookupHistory::addWordIf(cachePath, lookupWord, LookupHistory::Status::NotFound, recordHistory_);
}

void DictionaryLookupController::showReadError() {
  nextIsSuggestion = false;
  state = LookupState::ReadError;
  owner.requestUpdate();
}

void DictionaryLookupController::progressCallback(void* ctx, int percent) {
  auto* self = static_cast<DictionaryLookupController*>(ctx);
  self->lookupProgress = percent;
  // Intentionally no requestUpdate() here — popup is a single static frame.
}

void DictionaryLookupController::indexProgressCallback(void* ctx, const uint32_t done, const uint32_t total) {
  auto* self = static_cast<DictionaryLookupController*>(ctx);
  self->indexDone = done;
  self->indexTotal = total;
}

void DictionaryLookupController::showIndexingProgress() {
  const uint32_t total = indexTotal.load();
  if (total == 0 || lookupCancelRequested) return;
  const int percent = static_cast<int>(std::min<uint64_t>(100, static_cast<uint64_t>(indexDone.load()) * 100 / total));
  const unsigned long now = millis();
  if (shownIndexPercent >= 0 && (percent < shownIndexPercent + 5 || now - lastIndexDrawMs < 1500)) return;
  // Same overlay as the "Looking up" toast: drawn over the page under the render lock;
  // the page's next render after the lookup wipes it.
  RenderLock lock;
  if (shownIndexPercent < 0) {
    const Rect popup = GUI.drawPopup(renderer, tr(STR_DICT_INDEXING));
    indexPopupX = popup.x;
    indexPopupY = popup.y;
    indexPopupWidth = popup.width;
    indexPopupHeight = popup.height;
    LOG_INF("DICT", "Indexing the dictionary before its first lookup (%lu bytes)", static_cast<unsigned long>(total));
  }
  shownIndexPercent = percent;
  lastIndexDrawMs = now;
  if (indexPopupWidth > 0) {
    GUI.fillPopupProgress(renderer, Rect{indexPopupX, indexPopupY, indexPopupWidth, indexPopupHeight}, percent);
  }
}

bool DictionaryLookupController::cancelCallback(void* ctx) {
  return static_cast<DictionaryLookupController*>(ctx)->lookupCancelRequested;
}

void DictionaryLookupController::runLookup() {
  DictLookupCallbacks cbs;
  cbs.ctx = this;
  cbs.onProgress = &DictionaryLookupController::progressCallback;
  cbs.shouldCancel = &DictionaryLookupController::cancelCallback;
  cbs.onIndexProgress = &DictionaryLookupController::indexProgressCallback;
  const std::string dictionaryPath = Dictionary::readDictPath(cachePath.c_str());
  const auto search = [&](const std::string& path) {
    if (searchingAltForms_) {
      foundLocation = Dictionary::resolveAltFormIn(path, lookupWord, cbs);
    } else {
      if (path != preparedQuickIndexPath && Dictionary::prepareQuickIndexIn(path, cbs)) preparedQuickIndexPath = path;
      if (lookupCancelRequested) return;
      foundLocation = Dictionary::locateWithStemVariantsIn(path, lookupWord, &lookupMatchedStem, cbs);
      if (!foundLocation.found && !foundLocation.readError && shouldOfferAltForms_ && !hasAltForms_)
        hasAltForms_ = Dictionary::hasAltFormsAt(path);
    }
  };
  search(dictionaryPath);
  if (allowFallback_ && !dictionaryPath.empty() && !foundLocation.found && !foundLocation.readError &&
      !lookupCancelRequested) {
    DictionaryRegistry installed;
    if (!installed.scan(cbs)) lookupReadError = true;
    for (const auto& entry : installed.getEntries()) {
      if (lookupCancelRequested) break;
      if (entry.basePath == dictionaryPath) continue;
      search(entry.basePath);
      if (foundLocation.found) break;
      // A damaged secondary dictionary must not hide a match in a later one.
      if (foundLocation.readError) lookupReadError = true;
    }
  }
  lookupReadError = lookupReadError || foundLocation.readError;
  lookupCancelled = lookupCancelRequested.load();
  lookupDone = true;
  logDictionaryLookupTaskEnd();
  // Don't call requestUpdate(true) here - it triggers an unnecessary e-ink refresh
  // of the word select activity before transitioning to the definition activity.
  // The main loop polls lookupDone every ~10ms, so response time is still fast.
}

bool DictionaryLookupController::shouldShowPopup() {
  if (csptEntryCountCached == UINT32_MAX) {
    csptEntryCountCached = Dictionary::readCsptEntryCount(cachePath.c_str());
  }
  return csptEntryCountCached == 0 || csptEntryCountCached > AUTO_POPUP_CSPT_ENTRY_THRESHOLD;
}

// R3 06-dictionary geometry (A4 reference pixels, see DictionaryDefinitionR3.cpp): header,
// headword baseline 231, rule 262, text from 326, buttons 246 x 76 at 100 px above the
// bottom edge. Change source stays on the right, where the definition screen has it.
namespace {
using namespace OrbitInkTokens;
constexpr int kR3HeadwordBaseline = 231;
constexpr int kR3RuleTop = 262;
constexpr int kR3BodyTop = 326;
constexpr int kR3ButtonsTop = 668;

Rect r3NotFoundBackRect() { return Rect{kMargin, r3(48), r3Span(24, 76), r3Span(48, 76)}; }

Rect r3NotFoundButton(const GfxRenderer& renderer, const bool right) {
  const int top = renderer.getScreenHeight() - (r3(768) - r3(kR3ButtonsTop));
  const int width = (renderer.getScreenWidth() - 2 * kMargin - kGap) / 2;
  return Rect{right ? kMargin + width + kGap : kMargin, top, width, r3Span(kR3ButtonsTop, 76)};
}

bool r3Inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}
}  // namespace

bool DictionaryLookupController::r3NotFoundApplies() const {
  return mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void DictionaryLookupController::renderR3NotFound() {
  renderer.clearScreen();
  const int screenWidth = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  drawLucideIcon(renderer, ORBITINK_ICON(back), r3(43), r3(72));
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID,
                       Rect{r3x(104), kTitleTop, screenWidth - kMargin - r3x(104), kTitleHeight}, kTitleBaseline,
                       tr(STR_DICTIONARY), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);

  // The looked-up word as the headword, in the display font when it fits.
  const int width = screenWidth - 2 * kMargin;
  const int wordFont = OrbitInkUi::valueFont(renderer, DISPLAY_FONT_ID, lookupWord.c_str(), width);
  const std::string word = renderer.truncatedText(wordFont, lookupWord.c_str(), width, EpdFontFamily::BOLD);
  renderer.drawText(wordFont, kMargin, r3(kR3HeadwordBaseline) - renderer.getFontAscenderSize(wordFont), word.c_str(),
                    true, EpdFontFamily::BOLD);
  OrbitInkUi::drawRule(renderer, kMargin, r3(kR3RuleTop), width);
  const Rect left = r3NotFoundButton(renderer, false);
  const int lineStep = renderer.getLineHeight(UI_12_FONT_ID);
  const int bodyHeight = std::max(lineStep, left.y - r3(kR3BodyTop) - r3(16));
  OrbitInkUi::drawWrapped(renderer, UI_12_FONT_ID, Rect{kMargin, r3(kR3BodyTop), width, bodyHeight},
                          r3(kR3BodyTop) + renderer.getFontAscenderSize(UI_12_FONT_ID), lineStep, tr(STR_DICT_NO_ENTRY),
                          std::max(1, bodyHeight / lineStep));

  if (allowCreateClipping_) OrbitInkUi::drawButton(renderer, left, tr(STR_SAVE_CLIPPING), false);
  OrbitInkUi::drawButton(renderer, r3NotFoundButton(renderer, true), tr(STR_DICT_R3_CHANGE_SOURCE), false);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

DictionaryLookupController::LookupEvent DictionaryLookupController::handleR3NotFoundTap() {
  int x = 0;
  int y = 0;
  if (!mappedInput.wasScreenTapped(x, y)) return LookupEvent::None;
  if (r3Inside(r3NotFoundBackRect(), x, y)) return LookupEvent::NotFoundDismissedBack;
  if (r3Inside(r3NotFoundButton(renderer, true), x, y)) return LookupEvent::SwitchDictionary;
  if (allowCreateClipping_ && r3Inside(r3NotFoundButton(renderer, false), x, y)) return LookupEvent::CreateClipping;
  return LookupEvent::None;
}
