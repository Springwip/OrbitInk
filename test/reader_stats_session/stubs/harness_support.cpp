// T-STATS fakes: every call that leaves the statistics is printed in order.
#include "harness_support.h"

#include <cinttypes>
#include <cstdio>

#include "ReadingDailyMinutes.h"

extern unsigned long nowMs;

uint32_t esp_random() {
  static uint32_t state = 0x2545F491u;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

bool BookOrbitStatsQueue::captureNow(uint32_t& outEpochSeconds, bool& outApproximate) {
  outEpochSeconds = 1797000000u + static_cast<uint32_t>(nowMs / 1000UL);
  outApproximate = false;
  return true;
}

bool BookOrbitStatsQueue::queueSession(const std::string& dir, const std::vector<BookOrbitStatEvent>& events) {
  std::printf("BookOrbit queue %s: %zu events\n", dir.c_str(), events.size());
  for (const auto& e : events)
    std::printf("  start=%" PRIu32 " duration=%" PRIu32 " page=%u/%u era=%u flags=%u\n", e.startTime, e.durationSeconds,
                e.page, e.totalPages, e.era, e.flags);
  return true;
}

namespace SessionSummary {
int16_t percentX10(const float percent) {
  if (!(percent > 0.0f)) return 0;
  if (percent >= 100.0f) return 1000;
  return static_cast<int16_t>(percent * 10.0f + 0.5f);
}
void offer(const Data& d) {
  std::printf("session summary title=%s seconds=%" PRIu32 " pages=%" PRIu32 " start=%d end=%d left=%" PRIu32
              " finished=%d\n",
              d.title, d.seconds, d.pages, d.startPercentX10, d.endPercentX10, d.timeLeftSeconds, d.finished);
}
void clear() {}
}  // namespace SessionSummary

void ReadingDailyMinutes::recordSession(const uint32_t seconds) {
  std::printf("daily minutes record %" PRIu32 " s\n", seconds);
}
bool ReadingDailyMinutes::reset() { return true; }
