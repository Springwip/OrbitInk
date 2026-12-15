#include "TraceTiming.h"

#include <chrono>

namespace trace {
namespace detail {
std::atomic<bool> enabled{false};
}

namespace {
// Per phase: how many spans are open, when the outermost one opened (micros), and the
// time accumulated since the last takeTotals(). 32-bit atomics are lock-free on the C3
// and the S3; a phase longer than 71 minutes would wrap the microsecond counter.
std::atomic<uint32_t> depth[PHASE_COUNT];
std::atomic<uint32_t> openedAtUs[PHASE_COUNT];
std::atomic<uint32_t> totalUs[PHASE_COUNT];

size_t index(const Phase phase) { return static_cast<size_t>(phase); }

// Monotonic microseconds, truncated to 32 bits (differences stay right across the wrap).
// std::chrono rather than micros() keeps this file free of Arduino for host tests.
uint32_t nowUs() {
  return static_cast<uint32_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
          .count());
}
}  // namespace

void setEnabled(const bool on) {
  if (on) {
    for (size_t i = 0; i < PHASE_COUNT; ++i) {
      depth[i].store(0);
      totalUs[i].store(0);
    }
  }
  detail::enabled.store(on);
}

void begin(const Phase phase) {
  const size_t i = index(phase);
  if (i >= PHASE_COUNT) return;
  if (depth[i].fetch_add(1) == 0) openedAtUs[i].store(nowUs());
}

void end(const Phase phase) {
  const size_t i = index(phase);
  if (i >= PHASE_COUNT) return;
  uint32_t current = depth[i].load();
  // Never below zero: a span opened before setEnabled(true) cleared the depth still ends.
  while (current > 0 && !depth[i].compare_exchange_weak(current, current - 1)) {
  }
  if (current == 1) totalUs[i].fetch_add(nowUs() - openedAtUs[i].load());
}

void takeTotals(uint32_t outMs[PHASE_COUNT]) {
  const uint32_t now = nowUs();
  for (size_t i = 0; i < PHASE_COUNT; ++i) {
    uint32_t us = totalUs[i].exchange(0);
    if (depth[i].load() > 0) {
      // Still open: count up to now and restart its clock, so the time is not counted twice.
      us += now - openedAtUs[i].exchange(now);
    }
    outMs[i] = (us + 500) / 1000;
  }
}

}  // namespace trace
