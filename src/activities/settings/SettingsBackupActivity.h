#pragma once

#include <I18n.h>

#include "activities/Activity.h"
#include "util/SettingsBackup.h"

// Settings > System > Settings Backups: back the settings up now, or pick a backup (made
// before an update, by hand, or before a restore) and restore it, which restarts the reader.
// The screens are the shared option list and confirmation dialog; this activity only
// shows the outcome of a failed step.
class SettingsBackupActivity final : public Activity {
 public:
  SettingsBackupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SettingsBackup", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Working; }

 private:
  enum class State { Picking, Working, Failed };
  State state = State::Picking;
  StrId failure = StrId::STR_SETTINGS_BACKUP_FAILED;
  StrId failureHint = StrId::STR_SETTINGS_BACKUP_FAILED_HINT;
  SettingsBackup::Entry entries[SettingsBackup::KEEP];
  int count = 0;

  void showPicker();
  void onPicked(int index);
  void confirmRestore(int entryIndex);
  void fail(StrId message, StrId hint);
};
