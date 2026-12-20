#pragma once
// T-STATS (scripts/test_reader_stats_session.py): the settings the reader's statistics read.
#include <cstdint>
struct TestSettings {
  uint8_t clockUtcOffsetQ = 48;
  uint8_t trackReadingStats = 1;
  uint8_t sessionSummary = 1;
  bool shouldTrackReadingStats() const { return trackReadingStats != 0; }
  // Production default (two minutes); a 400 s page is idle and counts nothing.
  uint16_t getReadingIdleTimeThresholdSeconds() const { return 120; }
};
inline TestSettings SETTINGS;
