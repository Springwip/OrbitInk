#pragma once

#include "activities/Activity.h"
#include "util/OrphanCaches.h"

// Settings > System > Caches of Removed Books: counts the reading caches that books no
// longer on the card left behind, then frees them on request, keeping their reading state.
class OrphanCachesActivity final : public Activity {
 public:
  OrphanCachesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("OrphanCaches", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override { return state == State::Scanning || state == State::Cleaning; }
  bool preventAutoSleep() override { return state == State::Scanning || state == State::Cleaning; }

 private:
  enum class State { Scanning, Ready, Cleaning, Done, Failed };
  State state = State::Scanning;
  OrphanCaches::Summary summary;

  void runStep(State working);
};
