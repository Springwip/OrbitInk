#include "SleepTimer.h"

#include <Logging.h>

#include <atomic>

namespace SleepTimer {
namespace {
// Written by the drawer and the reader (main task), read by the main loop: atomics keep
// a render-task caller safe too.
std::atomic<uint8_t> selected{OFF};
std::atomic<uint32_t> deadlineMs{0};
std::atomic<bool> fired{false};
}  // namespace

void set(const uint8_t value, const uint32_t nowMs) {
  fired.store(false);
  selected.store(value);
  deadlineMs.store(value != OFF && value != END_OF_CHAPTER ? nowMs + static_cast<uint32_t>(value) * 60000u : 0);
  LOG_INF("SLP", "Sleep timer: %u", static_cast<unsigned>(value));
}

uint8_t choice() { return selected.load(); }

uint32_t minutesLeft(const uint32_t nowMs) {
  const uint8_t value = selected.load();
  if (value == OFF || value == END_OF_CHAPTER) return 0;
  const int32_t left = static_cast<int32_t>(deadlineMs.load() - nowMs);
  return left <= 0 ? 0 : (static_cast<uint32_t>(left) + 59999u) / 60000u;
}

void chapterEnded() {
  if (selected.load() == END_OF_CHAPTER) fired.store(true);
}

bool takeDue(const uint32_t nowMs) {
  const uint8_t value = selected.load();
  if (value == OFF) return false;
  const bool due = value == END_OF_CHAPTER ? fired.load() : static_cast<int32_t>(nowMs - deadlineMs.load()) >= 0;
  if (!due) return false;
  set(OFF, nowMs);
  return true;
}
}  // namespace SleepTimer
