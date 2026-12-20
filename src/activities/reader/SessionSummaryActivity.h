#pragma once

#include "activities/Activity.h"
#include "reading/SessionSummary.h"

// The summary of the reading session that just ended, shown once over Home: reading
// time, pages read, progress, time left in the book. Any button or a tap closes it.
class SessionSummaryActivity final : public Activity {
 public:
  SessionSummaryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const SessionSummary::Data& data)
      : Activity("SessionSummary", renderer, mappedInput), data(data) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  SessionSummary::Data data;
  // Input that started before the screen showed (the Back that closed the book) must
  // not close it at once.
  bool armed = false;
};
