#include "FirmwareRollbackActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "UpdatesR3.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/SettingsBackup.h"

void FirmwareRollbackActivity::onEnter() {
  Activity::onEnter();
  state = State::Checking;
  checked = false;
  requestUpdate();
}

void FirmwareRollbackActivity::check() {
  checked = true;
  requestUpdateAndWait();  // "Checking..." stays up while the slot is read (a few seconds)
  State next = State::Unavailable;
#if defined(SIMULATOR)
  // The simulator has no OTA slots (its firmware_flash is the package's stub).
  const esp_partition_t* other = nullptr;
#else
  const esp_partition_t* other = firmware_flash::otherAppPartition();
#endif
  if (!other) {
    result = firmware_flash::Result::NO_PARTITION;
  }
#if !defined(SIMULATOR)
  else {
    result = firmware_flash::validatePartitionImage(other, &version);
    if (result == firmware_flash::Result::OK) next = State::Confirming;
  }
#endif
  LOG_INF("ROLLBK", "Other slot: %s (version %s)", firmware_flash::resultName(result), version.name);
  {
    RenderLock lock(*this);
    state = next;
  }
  if (next == State::Confirming) {
    confirm();
  } else {
    requestUpdate();
  }
}

void FirmwareRollbackActivity::confirm() {
  // An image without a version tag predates OrbitInk's rollback: say what switching to it
  // means rather than naming it.
  char body[128];
  if (version.name[0]) {
    snprintf(body, sizeof(body),
             version.sameAsRunning ? tr(STR_FIRMWARE_ROLLBACK_SAME_FORMAT) : tr(STR_FIRMWARE_ROLLBACK_BODY_FORMAT),
             version.name);
  }
  // The change of version does not bring the reader's data back with it.
  std::string bodyText = version.name[0] ? body : tr(STR_FIRMWARE_ROLLBACK_UNKNOWN_VERSION);
  bodyText += ' ';
  bodyText += tr(STR_UPDATES_R3_NOTE);
  auto dialog =
      makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_FIRMWARE_ROLLBACK_PROMPT), bodyText);
  if (!dialog) {
    LOG_ERR("ROLLBK", "OOM: confirmation");
    finish();
    return;
  }
  dialog->setOptionLabels(StrId::STR_CANCEL, StrId::STR_FIRMWARE_ROLLBACK_CONFIRM);
  startActivityForResult(std::move(dialog), [this](const ActivityResult& answer) {
    if (answer.isCancelled) {
      finish();
      return;
    }
    switchVersion();
  });
}

void FirmwareRollbackActivity::switchVersion() {
  {
    RenderLock lock(*this);
    state = State::Switching;
  }
  requestUpdateAndWait();
  // As before an update: the settings this version wrote stay restorable.
  if (!SettingsBackup::create(SettingsBackupFormat::Reason::Update)) {
    LOG_ERR("ROLLBK", "Settings backup before the switch failed; switching anyway");
  }
  // Validates the slot again: nothing is written unless it is still the image shown.
#if defined(SIMULATOR)
  result = firmware_flash::Result::NO_PARTITION;
#else
  result = firmware_flash::bootOtherPartition();
#endif
  if (result != firmware_flash::Result::OK) {
    {
      RenderLock lock(*this);
      state = State::Failed;
    }
    requestUpdate();
    return;
  }
  LOG_INF("ROLLBK", "Restarting into %s", version.name);
  delay(1500);
  ESP.restart();
}

void FirmwareRollbackActivity::loop() {
  if (state == State::Checking && !checked) {
    check();
    return;
  }
  if (state != State::Unavailable && state != State::Failed) return;
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    finish();
  }
}

void FirmwareRollbackActivity::render(RenderLock&&) {
  if (state == State::Confirming) return;  // the dialog is on top
  if (UpdatesR3::applies(renderer, mappedInput)) {
    // The Update page, with where this stands in place of its rows.
    UpdatesR3::Panel panel;
    switch (state) {
      case State::Checking:
        panel.title = tr(STR_FIRMWARE_ROLLBACK);
        panel.text = tr(STR_FIRMWARE_ROLLBACK_CHECKING);
        break;
      case State::Switching:
        panel.title = tr(STR_FIRMWARE_ROLLBACK);
        panel.text = tr(STR_RESTARTING_HINT);
        break;
      case State::Unavailable:
        panel.title = tr(STR_FIRMWARE_ROLLBACK_NONE);
        panel.text = tr(STR_FIRMWARE_ROLLBACK_NONE_HINT);
        break;
      default:
        panel.title = tr(STR_FIRMWARE_ROLLBACK_FAILED);
        panel.text = firmware_flash::resultName(result);
        break;
    }
    renderer.clearScreen();
    UpdatesR3::draw(renderer, "", &panel, UpdatesR3::Hit::None, false);
    renderer.displayBuffer();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  const bool canLeave = state == State::Unavailable || state == State::Failed;
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (canLeave && mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_FIRMWARE_ROLLBACK), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_FIRMWARE_ROLLBACK));
  }
  const auto lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = (pageHeight - lineHeight) / 2;
  const Rect textArea{metrics.contentSidePadding, 0, pageWidth - metrics.contentSidePadding * 2, pageHeight};
  const int below = top + lineHeight + metrics.verticalSpacing;
  switch (state) {
    case State::Checking:
      renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_FIRMWARE_ROLLBACK_CHECKING));
      break;
    case State::Switching:
      renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_RESTARTING_HINT), true, EpdFontFamily::BOLD);
      break;
    case State::Unavailable:
      renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_FIRMWARE_ROLLBACK_NONE), true, EpdFontFamily::BOLD);
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, below, tr(STR_FIRMWARE_ROLLBACK_NONE_HINT),
                                       3);
      break;
    case State::Failed:
      renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_FIRMWARE_ROLLBACK_FAILED), true, EpdFontFamily::BOLD);
      // Stable identifier, not translated: a photo carries the same reason as the log.
      UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, below, firmware_flash::resultName(result), 2);
      break;
    case State::Confirming:
      break;
  }
  if (canLeave) {
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
