#include "SimulatorWallClock.h"

#include <atomic>
#include <cstdlib>

extern "C" time_t __real_time(time_t* out);

namespace {
std::atomic<bool> pinned{false};
std::atomic<time_t> pinnedAt{0};

// CROSSINK_SIM_FROZEN_UTC=<seconds> pins the clock from the first instruction on, for smokes
// whose result depends on the date (time zone guess at settings load).
struct FrozenFromEnvironment {
  FrozenFromEnvironment() {
    const char* value = std::getenv("CROSSINK_SIM_FROZEN_UTC");
    if (!value || !*value) return;
    pinnedAt.store(static_cast<time_t>(std::strtoll(value, nullptr, 10)));
    pinned.store(true);
  }
} frozenFromEnvironment;
}  // namespace

// Linked in place of time() by -Wl,--wrap=time ([simulator-base] in platformio.ini).
extern "C" time_t __wrap_time(time_t* out) {
  const time_t now = pinned.load() ? pinnedAt.load() : __real_time(nullptr);
  if (out) *out = now;
  return now;
}

namespace SimulatorWallClock {
void freeze() {
  pinnedAt.store(__real_time(nullptr));
  pinned.store(true);
}
void freezeAt(const time_t utc) {
  pinnedAt.store(utc);
  pinned.store(true);
}
void thaw() { pinned.store(false); }
bool frozen() { return pinned.load(); }
}  // namespace SimulatorWallClock
