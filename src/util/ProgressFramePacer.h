#pragma once

#include <cstddef>
#include <cstdint>

// Paces the redraws of a progress screen during a download: the first frame and the
// final one (everything received) are drawn at once, the others at most one per interval.
// A callback every 64 KB used to request a fast refresh each time: a chain of quick
// partial refreshes ghosts e-ink, and on panels like the Metalio's it darkened the screen
// (crossink-xray 246a4a2, MIT, observed the same). Two seconds keeps the bar moving.
class ProgressFramePacer {
 public:
  static constexpr uint32_t DEFAULT_INTERVAL_MS = 2000;

  explicit ProgressFramePacer(const uint32_t intervalMs = DEFAULT_INTERVAL_MS) : interval(intervalMs) {}

  // A new download (or a new file of one): its first frame is drawn at once.
  void reset() { started = false; }

  // `now` in milliseconds (millis()); wraps safely. A total of 0 means unknown size.
  bool due(const size_t done, const size_t total, const uint32_t now) {
    const bool complete = total > 0 && done >= total;
    if (started && !complete && static_cast<uint32_t>(now - last) < interval) return false;
    started = true;
    last = now;
    return true;
  }

 private:
  uint32_t interval;
  uint32_t last = 0;
  bool started = false;
};
