#pragma once

#include "activities/Activity.h"
#include "sync/SyncCheck.h"

// Settings > System > Diagnostics > Check Sync Data: the state of every BookOrbit sync
// file, with a repair for what can be fixed without losing readable data (lot 5f).
class SyncCheckActivity final : public Activity {
 public:
  SyncCheckActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SyncCheck", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override { return state == State::Checking || state == State::Repairing; }
  bool preventAutoSleep() override { return state == State::Checking || state == State::Repairing; }

 private:
  enum class State { Checking, Ready, Repairing, Failed };
  State state = State::Checking;
  bool repaired = false;
  SyncCheck::Report report;

  void runStep(State working);
  bool canRepair() const { return state == State::Ready && report.repairable() > 0; }
};
