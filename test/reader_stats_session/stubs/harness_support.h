#pragma once
// T-STATS fakes for what the reader's statistics call outside the statistics modules.
#include <BookOrbitStatsQueue.h>

#include <cstdint>
#include <string>

#include "SessionSummary.h"

struct BookOrbitStoreFake {
  bool hasCredentials() const { return true; }
};
inline BookOrbitStoreFake BOOKORBIT_STORE;
struct WallClock {
  static uint32_t era() { return 3; }
};
namespace BookContentId {
inline std::string bookStateDir(const std::string& path) { return "/.orbitink/state" + path; }
}  // namespace BookContentId
