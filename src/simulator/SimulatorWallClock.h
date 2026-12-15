#pragma once

#include <ctime>

// Simulator only: the smokes that compare two renders of a screen showing the clock
// freeze the wall clock between them, so a minute turning over between the renders
// cannot fail the comparison. The simulator links with -Wl,--wrap=time, so every
// time() call of the firmware and its libraries reads the frozen value while it is set.
namespace SimulatorWallClock {
void freeze();              // pins the current time
void freezeAt(time_t utc);  // pins a chosen time (time zone smoke)
void thaw();
bool frozen();

// Freezes for its lifetime (keeps an outer freeze).
class Freeze {
 public:
  Freeze() : wasFrozen(frozen()) {
    if (!wasFrozen) freeze();
  }
  ~Freeze() {
    if (!wasFrozen) thaw();
  }
  Freeze(const Freeze&) = delete;
  Freeze& operator=(const Freeze&) = delete;

 private:
  bool wasFrozen;
};
}  // namespace SimulatorWallClock
