#include "NetworkInPlace.h"

#include <BoardConfig.h>
#include <Logging.h>
#include <esp_heap_caps.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace {
// Deliberately generous; below them the restart remains the path.
constexpr size_t MIN_INTERNAL_FREE = 100 * 1024;
constexpr size_t MIN_INTERNAL_BLOCK = 40 * 1024;

bool minimal = false;

#if FREEINK_DEVICE_EEGO_A4
bool enoughMemory(const size_t minFree, const char* const yes, const char* const no) {
  if (heap_caps_get_total_size(MALLOC_CAP_SPIRAM) == 0) return false;
  constexpr uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const size_t freeInternal = heap_caps_get_free_size(caps);
  const size_t largestInternal = heap_caps_get_largest_free_block(caps);
  const bool ok = freeInternal >= minFree && largestInternal >= MIN_INTERNAL_BLOCK;
  LOG_INF("ACT", "Network screen %s (internal free=%u largest=%u)", ok ? yes : no, static_cast<unsigned>(freeInternal),
          static_cast<unsigned>(largestInternal));
  return ok;
}
#else
bool enoughMemory(size_t, const char*, const char*) { return false; }
#endif
}  // namespace

void NetworkInPlace::setMinimalBoot(const bool value) { minimal = value; }

bool NetworkInPlace::minimalBoot() { return minimal; }

bool NetworkInPlace::canOpen() {
  size_t minFree = MIN_INTERNAL_FREE;
#ifdef SIMULATOR
  // Off unless a run asks for it, with the free bytes that open a screen in place: a low
  // figure lets a scenario run short of memory later on. The other scenarios cover the restarts.
  const char* const asked = std::getenv("ORBITINK_SIM_NETWORK_IN_PLACE");
  if (asked == nullptr) return false;
  minFree = std::strtoul(asked, nullptr, 10);
#endif
  return enoughMemory(minFree, "opens in place", "needs a network boot");
}

bool NetworkInPlace::canLeave() {
  return !minimal && enoughMemory(MIN_INTERNAL_FREE, "closes in place", "closes with a restart");
}
