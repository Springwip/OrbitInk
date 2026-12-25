#pragma once

#include "I18nKeys.h"
#include "UpdatesR3.h"
#include "activities/Activity.h"
#include "activities/ScreenTransitionRefresh.h"
#include "network/OtaUpdater.h"
#include "util/ProgressFramePacer.h"

class OtaUpdateActivity : public Activity {
#ifdef SIMULATOR
  friend struct ScreenCalibrationSmokeTest;
#endif
  enum State {
    WIFI_SELECTION,
    CHECKING_FOR_UPDATE,
    WAITING_CONFIRMATION,
    UPDATE_IN_PROGRESS,
    NO_UPDATE,
    FAILED,
    FINISHED,
    SHUTTING_DOWN
  };

  // Can't initialize this to 0 or the first render doesn't happen
  static constexpr unsigned int UNINITIALIZED_PERCENTAGE = 111;

  State state = WIFI_SELECTION;
  ScreenTransitionRefresh screenTransitionRefresh;
  unsigned int lastUpdaterPercentage = UNINITIALIZED_PERCENTAGE;
  StrId failureMessage = StrId::STR_UPDATE_FAILED;
  // NO_UPDATE because Stable found no final release at all (only pre-releases are published).
  bool noFinalRelease = false;
  bool installing = false;  // FAILED came from the install, not from the check
  OtaUpdater updater;
  ProgressFramePacer progressPacer;  // install task only

  void onWifiSelectionComplete(bool success);
  void runUpdateInstall();
  UpdatesR3::Panel panel(char* buffer, size_t size) const;
  void renderUpdatesPage();
  bool handleUpdatesPageInput();

 public:
  explicit OtaUpdateActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("OtaUpdate", renderer, mappedInput), updater() {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == CHECKING_FOR_UPDATE || state == UPDATE_IN_PROGRESS; }
  bool skipLoopDelay() override {
    return state == CHECKING_FOR_UPDATE || state == UPDATE_IN_PROGRESS || state == FINISHED || state == SHUTTING_DOWN;
  }
};
