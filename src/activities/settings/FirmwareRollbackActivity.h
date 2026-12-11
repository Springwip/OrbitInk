#pragma once

#include <I18n.h>

#include "activities/Activity.h"
#include "network/FirmwareFlasher.h"

// Settings > System > Previous Version: boots the firmware kept in the other OTA slot (the
// version before the last update) after checking its image the way an update file is
// checked. The settings are backed up first, as before an update.
class FirmwareRollbackActivity final : public Activity {
 public:
  FirmwareRollbackActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("FirmwareRollback", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Checking || state == State::Switching; }

 private:
  enum class State { Checking, Confirming, Switching, Unavailable, Failed };
  State state = State::Checking;
  bool checked = false;
  firmware_flash::PartitionVersion version;
  firmware_flash::Result result = firmware_flash::Result::OK;

  void check();
  void confirm();
  void switchVersion();
};
