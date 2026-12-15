#include "SettingsBackupActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/LocalTime.h"

namespace {
StrId reasonLabel(const SettingsBackupFormat::Reason reason) {
  switch (reason) {
    case SettingsBackupFormat::Reason::Update:
      return StrId::STR_SETTINGS_BACKUP_REASON_UPDATE;
    case SettingsBackupFormat::Reason::Restore:
      return StrId::STR_SETTINGS_BACKUP_REASON_RESTORE;
    case SettingsBackupFormat::Reason::Manual:
      break;
  }
  return StrId::STR_SETTINGS_BACKUP_REASON_MANUAL;
}

std::string describe(const SettingsBackup::Entry& entry) {
  char when[24];
  if (entry.manifest.utc > 0) {
    // Stored in UTC; shown in the reader's time zone, as the clock does.
    const time_t local =
        static_cast<time_t>(entry.manifest.utc) + LocalTime::offsetSecondsAt(static_cast<time_t>(entry.manifest.utc));
    tm parts{};
    gmtime_r(&local, &parts);
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &parts);
  } else {
    snprintf(when, sizeof(when), "%s", tr(STR_SETTINGS_BACKUP_NO_DATE));
  }
  char line[128];
  snprintf(line, sizeof(line), tr(STR_SETTINGS_BACKUP_ROW_FORMAT), when, entry.manifest.version,
           I18N.get(reasonLabel(entry.manifest.reason)));
  return line;
}
}  // namespace

void SettingsBackupActivity::onEnter() {
  Activity::onEnter();
  showPicker();
}

void SettingsBackupActivity::showPicker() {
  state = State::Picking;
  count = SettingsBackup::list(entries, SettingsBackup::KEEP);
  std::vector<std::string> options;
  options.reserve(static_cast<size_t>(count) + 1);
  options.emplace_back(tr(STR_SETTINGS_BACKUP_NOW));
  for (int i = 0; i < count; ++i) options.push_back(describe(entries[i]));
  auto picker = makeUniqueNoThrow<OptionSelectionActivity>(renderer, mappedInput, "SettingsBackupPick",
                                                           StrId::STR_SETTINGS_BACKUPS, std::move(options),
                                                           OptionSelectionActivity::NO_CURRENT, false, true);
  if (!picker) {
    LOG_ERR("SETBAK", "OOM: backup picker");
    finish();
    return;
  }
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      finish();
      return;
    }
    onPicked(std::get<OptionSelectionResult>(result.data).index);
  });
}

void SettingsBackupActivity::onPicked(const int index) {
  if (index == 0) {
    {
      RenderLock lock(*this);
      state = State::Working;
    }
    requestUpdateAndWait();
    if (!SettingsBackup::create(SettingsBackupFormat::Reason::Manual)) {
      fail(StrId::STR_SETTINGS_BACKUP_FAILED, StrId::STR_SETTINGS_BACKUP_FAILED_HINT);
      return;
    }
    showPicker();  // the new backup now heads the list
    return;
  }
  if (index - 1 < count) confirmRestore(index - 1);
}

void SettingsBackupActivity::confirmRestore(const int entryIndex) {
  const unsigned number = entries[entryIndex].number;
  auto confirm = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_SETTINGS_RESTORE_PROMPT),
                                                         describe(entries[entryIndex]));
  if (!confirm) {
    LOG_ERR("SETBAK", "OOM: restore confirmation");
    finish();
    return;
  }
  confirm->setOptionLabels(StrId::STR_CANCEL, StrId::STR_SETTINGS_RESTORE_CONFIRM);
  startActivityForResult(std::move(confirm), [this, number](const ActivityResult& result) {
    if (result.isCancelled) {
      showPicker();
      return;
    }
    {
      RenderLock lock(*this);
      state = State::Working;
    }
    requestUpdateAndWait();
    if (!SettingsBackup::restore(number)) {
      fail(StrId::STR_SETTINGS_RESTORE_FAILED, StrId::STR_SETTINGS_RESTORE_FAILED_HINT);
      return;
    }
    // The stores in RAM still hold the replaced values: restart before anything saves them.
    LOG_INF("SETBAK", "Restarting to load the restored settings");
    delay(200);
    ESP.restart();
  });
}

void SettingsBackupActivity::fail(const StrId message, const StrId hint) {
  {
    RenderLock lock(*this);
    failure = message;
    failureHint = hint;
    state = State::Failed;
  }
  requestUpdate();
}

void SettingsBackupActivity::loop() {
  if (state != State::Failed) return;
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    showPicker();
  }
}

void SettingsBackupActivity::render(RenderLock&&) {
  if (state == State::Picking) return;  // the picker or the dialog is on top
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (state == State::Failed && mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_SETTINGS_BACKUPS), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_SETTINGS_BACKUPS));
  }
  const auto lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = (pageHeight - lineHeight) / 2;
  const Rect textArea{metrics.contentSidePadding, 0, pageWidth - metrics.contentSidePadding * 2, pageHeight};
  if (state == State::Working) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_SETTINGS_BACKUP_WORKING));
  } else {
    renderer.drawCenteredText(UI_10_FONT_ID, top, I18N.get(failure), true, EpdFontFamily::BOLD);
    UITheme::drawCenteredWrappedText(renderer, textArea, UI_10_FONT_ID, top + lineHeight + metrics.verticalSpacing,
                                     I18N.get(failureHint), 3);
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
