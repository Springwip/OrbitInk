#include <CrossPointSettings.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include "DailyReadingStats.h"
#include "KOReaderPageTimes.h"
using namespace DailyReadingStats;
namespace DailyReadingStats {
void resetForTest();
}
class DailyReading : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    resetForTest();
  }
};
static ReadingStatsDateTime dt(uint8_t day, uint8_t hour = 0, uint8_t minute = 0, uint8_t second = 0) {
  return {{2026, 10, day}, hour, minute, second};
}
static uint32_t dayOf(uint8_t day) { return readingStatsDayIndex(dt(day).date); }
static uint32_t secondsOn(uint8_t day) {
  Counter c;
  EXPECT_TRUE(flush());
  EXPECT_TRUE(read(dayOf(day), c));
  return c.seconds;
}
TEST_F(DailyReading, SplitsMidnightAndKeepsSeconds) {
  Session s;
  s.start(dt(1, 23, 59, 45), 48);
  EXPECT_TRUE(s.accept(dt(2, 0, 0, 15), 48, 30, 30));
  EXPECT_EQ(secondsOn(1), 15u);
  EXPECT_EQ(secondsOn(2), 15u);
  s.start(dt(2, 0, 1, 0), 48);
  EXPECT_TRUE(s.accept(dt(2, 0, 1, 11), 48, 11, 41));
  EXPECT_EQ(secondsOn(2), 26u);
}
TEST_F(DailyReading, PreservesSessionMinimumAndPauses) {
  Session s;
  s.start(dt(3, 12), 48);
  EXPECT_TRUE(s.accept(dt(3, 12, 0, 5), 48, 5, 5));
  EXPECT_EQ(secondsOn(3), 0u);
  // An overlay/idle boundary resumes at 13:00, never at the session's 12:00 start.
  s.start(dt(3, 13), 48);
  EXPECT_TRUE(s.accept(dt(3, 13, 0, 5), 48, 5, 10));
  EXPECT_EQ(secondsOn(3), 10u);
  Session shortSession;
  shortSession.start(dt(4, 12), 48);
  shortSession.accept(dt(4, 12, 0, 9), 48, 9, 9);
  shortSession.reset();
  EXPECT_EQ(secondsOn(4), 0u);
}
TEST_F(DailyReading, RejectsClockChangesAndUnavailableDates) {
  Session s;
  s.start({}, 48);
  EXPECT_TRUE(s.accept(dt(5, 12), 48, 60, 60));
  s.start(dt(5, 12), 48);
  EXPECT_TRUE(s.accept(dt(5, 13), 48, 60, 120));
  s.start(dt(5, 12), 48);
  EXPECT_TRUE(s.accept(dt(5, 12, 1), 49, 60, 180));
  s.start(dt(5, 12), 48);
  EXPECT_TRUE(s.accept({}, 48, 60, 240));
  EXPECT_EQ(secondsOn(5), 0u);
}
TEST_F(DailyReading, PendingShortIntervalsCanSpanNineDays) {
  Session s;
  for (uint8_t day = 6; day < 15; ++day) {
    s.start(dt(day, 12), 48);
    EXPECT_TRUE(s.accept(dt(day, 12, 0, 1), 48, 1, day - 5));
  }
  s.start(dt(15, 23, 59, 59), 48);
  EXPECT_TRUE(s.accept(dt(16, 0, 0, 1), 48, 2, 11));
  EXPECT_EQ(secondsOn(6), 1u);
  EXPECT_EQ(secondsOn(15), 1u);
  EXPECT_EQ(secondsOn(16), 1u);
}
TEST_F(DailyReading, DebouncesAndRetainsMonotonicAcknowledgements) {
  const uint32_t day = dayOf(17);
  EXPECT_TRUE(record(day, 11));
  Counter c;
  EXPECT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 0u);  // no page-turn write yet
  EXPECT_TRUE(flush());
  EXPECT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 11u);
  c.uploaded = c.seconds;
  EXPECT_TRUE(write(day, c));
  EXPECT_TRUE(record(day, 9));
  EXPECT_TRUE(flush());
  EXPECT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 20u);
  EXPECT_EQ(c.uploaded, 11u);
  EXPECT_FALSE(write(day, {19, 11}));
}
TEST_F(DailyReading, SecondsForIncludesUncheckpointedSeconds) {
  const uint32_t day = dayOf(28);
  uint32_t seconds = 99;
  EXPECT_TRUE(secondsFor(dayOf(29), seconds));
  EXPECT_EQ(seconds, 0u);  // missing day reads as zero
  EXPECT_TRUE(record(day, 7));
  EXPECT_TRUE(secondsFor(day, seconds));
  EXPECT_EQ(seconds, 7u);  // cached before the five-minute checkpoint
  EXPECT_TRUE(flush());
  EXPECT_TRUE(secondsFor(day, seconds));
  EXPECT_EQ(seconds, 7u);
}
TEST_F(DailyReading, SummarizesTodayAndSevenCalendarDays) {
  const auto day = [](uint8_t month, uint8_t d) { return readingStatsDayIndex({2026, month, d}); };
  EXPECT_TRUE(write(day(10, 31), {600, 0}));  // outside the window
  EXPECT_TRUE(write(day(11, 1), {700, 0}));
  EXPECT_TRUE(write(day(11, 4), {70, 0}));
  EXPECT_TRUE(record(day(11, 7), 30));  // cached, not yet checkpointed
  Summary summary = summarize(day(11, 7));
  EXPECT_TRUE(summary.hasToday);
  EXPECT_EQ(summary.todaySeconds, 30u);
  EXPECT_TRUE(summary.hasSevenDayAverage);
  EXPECT_EQ(summary.sevenDayAverageSeconds, 114u);  // (700 + 70 + 30) / 7, zero days included
  summary = summarize(day(11, 9));
  EXPECT_TRUE(summary.hasToday);
  EXPECT_EQ(summary.todaySeconds, 0u);
  EXPECT_EQ(summary.sevenDayAverageSeconds, 14u);  // (70 + 30) / 7

  ASSERT_TRUE(flush());
  for (const char* path : {"/.orbitink/daily_reading/2026-11.a.bin", "/.orbitink/daily_reading/2026-11.b.bin"}) {
    Storage.files[path]->bytes[20] ^= 1;
  }
  resetForTest();
  summary = summarize(day(11, 14));
  EXPECT_FALSE(summary.hasToday);
  EXPECT_FALSE(summary.hasSevenDayAverage);
}
TEST_F(DailyReading, LocalOffsetAndDateValidation) {
  ReadingStatsDateTime out;
  SETTINGS.clockUtcOffsetQ = 47;
  EXPECT_TRUE(getCurrentLocalDailyReadingDateTime(out));
  EXPECT_EQ(out.date.day, 30);
  EXPECT_EQ(out.date.month, 9);
  EXPECT_EQ(out.hour, 23);
  EXPECT_EQ(out.minute, 45);
  EXPECT_EQ(out.second, 10);
  SETTINGS.clockUtcOffsetQ = 255;
  EXPECT_FALSE(getCurrentLocalDailyReadingDateTime(out));
  SETTINGS.clockUtcOffsetQ = 48;
  halClock.valid = false;
  EXPECT_FALSE(getCurrentLocalDailyReadingDateTime(out));
  halClock.valid = true;
  EXPECT_FALSE((ReadingStatsDateTime{{2026, 2, 29}, 0, 0, 0}.isValid()));
  EXPECT_FALSE((ReadingStatsDateTime{{2026, 1, 1}, 24, 0, 0}.isValid()));
  EXPECT_TRUE((ReadingStatsDateTime{{2028, 2, 29}, 23, 59, 59}.isValid()));
}
TEST_F(DailyReading, KeepsDeferredShortSecondsAfterTransientStorageFault) {
  Session s;
  ASSERT_TRUE(record(dayOf(22), 11));
  ASSERT_TRUE(record(dayOf(23), 11));
  s.start(dt(24, 12), 48);
  ASSERT_TRUE(s.accept(dt(24, 12, 0, 5), 48, 5, 5));
  faults.failOpenWrite = true;  // Failure evicting the midnight cache slot before accepting the pending day.
  s.start(dt(24, 13), 48);
  EXPECT_FALSE(s.accept(dt(24, 13, 0, 5), 48, 5, 10));
  faults.failOpenWrite = false;
  s.start(dt(24, 14), 48);
  EXPECT_TRUE(s.accept(dt(24, 14, 0, 5), 48, 5, 15));
  EXPECT_EQ(secondsOn(24), 15u);
}
TEST_F(DailyReading, RecoveredUploadAckCanRetryAfterPublishFailure) {
  const uint32_t day = dayOf(25);
  ASSERT_TRUE(record(day, 60));
  ASSERT_TRUE(flush());
  Counter c;
  ASSERT_TRUE(read(day, c));
  c.uploaded = c.seconds;
  faults.failSync = true;
  EXPECT_FALSE(write(day, c));
  ASSERT_TRUE(record(day, 10));
  ASSERT_TRUE(flush());
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 70u);
  EXPECT_EQ(c.uploaded, 60u);
}

TEST_F(DailyReading, ReaderGateRejectsIdleAndStoppedSleepOrOverlayTimers) {
  uint32_t seconds = 0;
  EXPECT_TRUE(readingStatsIntervalSeconds(121000, 1000, 120, seconds));
  EXPECT_EQ(seconds, 120u);
  EXPECT_TRUE(readingStatsIntervalSeconds(121999, 1000, 120, seconds));
  EXPECT_EQ(seconds, 120u);
  EXPECT_FALSE(readingStatsIntervalSeconds(122000, 1000, 120, seconds));
  EXPECT_EQ(seconds, 0u);
  EXPECT_FALSE(readingStatsIntervalSeconds(100000, 0, 120, seconds));  // sleep/lock/overlay stop
  EXPECT_FALSE(readingStatsIntervalSeconds(1999, 1000, 120, seconds));
  EXPECT_TRUE(readingStatsIntervalSeconds(3999, UINT32_MAX - 1000, 120, seconds));
  EXPECT_EQ(seconds, 5u);
  EXPECT_TRUE(readingStatsIntervalSeconds(200500, 200000, 120, seconds) ==
              false);  // fresh resume starts a new interval
}

// Field log J2 / beta.3 n° 31: BookOrbit page events follow KOReader's statistics rule.
TEST_F(DailyReading, BookOrbitPageEventsSkipShortViewsRoundAndCapAt120s) {
  uint32_t seconds = 99;
  EXPECT_FALSE(bookOrbitPageSeconds(0, seconds));
  EXPECT_EQ(seconds, 0u);
  EXPECT_FALSE(bookOrbitPageSeconds(4999, seconds));  // under 5 s: not a read page
  EXPECT_TRUE(bookOrbitPageSeconds(5000, seconds));
  EXPECT_EQ(seconds, 5u);
  EXPECT_TRUE(bookOrbitPageSeconds(5499, seconds));
  EXPECT_EQ(seconds, 5u);
  EXPECT_TRUE(bookOrbitPageSeconds(5500, seconds));  // rounded, not truncated (2.9 s gave 2 s)
  EXPECT_EQ(seconds, 6u);
  EXPECT_TRUE(bookOrbitPageSeconds(119600, seconds));
  EXPECT_EQ(seconds, 120u);
  EXPECT_TRUE(bookOrbitPageSeconds(40u * 60u * 1000u, seconds));  // a page left open 40 min
  EXPECT_EQ(seconds, 120u);
  EXPECT_TRUE(bookOrbitPageSeconds(UINT32_MAX, seconds));
  EXPECT_EQ(seconds, 120u);
}

// The same page turns, counted by KOReader's own code: BookOrbit must add up both readers alike.
TEST_F(DailyReading, BookOrbitPageEventsCountWhatKOReaderCounts) {
  for (const auto& view : KOREADER_PAGE_TIMES) {
    SCOPED_TRACE(view.staySeconds);
    uint32_t counted = 0, shown = 0;
    EXPECT_EQ(bookOrbitPageSeconds(view.staySeconds * 1000, counted, &shown), view.counted != 0);
    EXPECT_EQ(counted, view.counted);
    if (view.counted != 0) {
      EXPECT_EQ(bookOrbitPageStart(view.shownAt + view.staySeconds, shown), view.shownAt);
    }
  }
}

TEST_F(DailyReading, BookOrbitPageEventStartsWhenThePageReallyAppeared) {
  // L2 J2-a: a page left 10 min is counted 120 s but stays dated from its real display time.
  uint32_t counted = 0, shown = 99;
  EXPECT_FALSE(bookOrbitPageSeconds(4999, counted, &shown));
  EXPECT_EQ(shown, 0u);
  ASSERT_TRUE(bookOrbitPageSeconds(10u * 60u * 1000u + 400u, counted, &shown));
  EXPECT_EQ(counted, 120u);
  EXPECT_EQ(shown, 600u);
  EXPECT_EQ(bookOrbitPageStart(1000000u, shown), 1000000u - 600u);
  ASSERT_TRUE(bookOrbitPageSeconds(5500, counted, &shown));
  EXPECT_EQ(counted, 6u);
  EXPECT_EQ(shown, 6u);
  EXPECT_EQ(bookOrbitPageStart(3u, 600u), 3u);  // no clock before 1970 + 10 min: keep now
}

static std::string legacyFile(uint32_t day, const char* suffix = "") {
  char path[64];
  snprintf(path, sizeof(path), "%s/%05u.bin%s", DIRECTORY, day, suffix);
  return path;
}
static void seedLegacy(uint32_t day, Counter counter, const char* suffix = "") {
  Storage.mkdir(DIRECTORY);
  uint8_t bytes[13] = {1};
  for (int i = 0; i < 4; ++i) {
    bytes[1 + i] = counter.seconds >> (8 * i);
    bytes[5 + i] = counter.uploaded >> (8 * i);
  }
  uint32_t hash = 2166136261u ^ day;
  for (int i = 0; i < 9; ++i) hash = (hash ^ bytes[i]) * 16777619u;
  for (int i = 0; i < 4; ++i) bytes[9 + i] = hash >> (8 * i);
  FsFile f;
  ASSERT_TRUE(Storage.openFileForWrite("test", legacyFile(day, suffix), f));
  ASSERT_EQ(f.write(bytes, sizeof(bytes)), sizeof(bytes));
  ASSERT_TRUE(f.close());
}
static std::string monthFile(const char* date, char slot) {
  return std::string(DIRECTORY) + "/" + date + "." + slot + ".bin";
}
static void reboot() {
  faults = {};
  resetForTest();
}
TEST_F(DailyReading, MonthUsesAtMostTwoFilesAndSkipsUnchangedWrites) {
  for (uint8_t day = 1; day <= 31; ++day) ASSERT_TRUE(write(dayOf(day), {day * 100u, 0}));
  ASSERT_EQ(Storage.files.size(), 3u);  // directory plus two fixed snapshots
  EXPECT_EQ(Storage.files.at(monthFile("2026-10", 'a'))->bytes.size(), 264u);
  EXPECT_EQ(Storage.files.at(monthFile("2026-10", 'b'))->bytes.size(), 264u);
  size_t writes = faults.writes;
  ASSERT_TRUE(write(dayOf(31), {3100, 0}));
  EXPECT_EQ(faults.writes, writes);
  reboot();
  for (uint8_t day = 1; day <= 31; ++day) {
    Counter c;
    ASSERT_TRUE(read(dayOf(day), c));
    EXPECT_EQ(c.seconds, day * 100u);
  }
}
TEST_F(DailyReading, EveryTornWriteFallsBackToPreviousSnapshot) {
  for (int cut = 0; cut < 264; ++cut) {
    SCOPED_TRACE(cut);
    Storage.reset();
    reboot();
    ASSERT_TRUE(write(dayOf(1), {100, 20}));
    faults.bytesUntilFailure = cut;
    EXPECT_FALSE(write(dayOf(1), {200, 100}));
    reboot();
    Counter c;
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 100u);
    EXPECT_EQ(c.uploaded, 20u);
    ASSERT_TRUE(write(dayOf(1), {200, 100}));
  }
}
TEST_F(DailyReading, MigrationSurvivesEveryInterruptedSnapshotWrite) {
  for (int cut = 0; cut < 528; ++cut) {
    SCOPED_TRACE(cut);
    Storage.reset();
    reboot();
    seedLegacy(dayOf(1), {100, 20});
    seedLegacy(dayOf(2), {200, 100}, ".tmp");
    faults.bytesUntilFailure = cut;
    Counter c;
    EXPECT_FALSE(read(dayOf(1), c));
    EXPECT_TRUE(Storage.exists(legacyFile(dayOf(1)).c_str()));
    EXPECT_TRUE(Storage.exists(legacyFile(dayOf(2), ".tmp").c_str()));
    reboot();
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 100u);
    EXPECT_EQ(c.uploaded, 20u);
    ASSERT_TRUE(read(dayOf(2), c));
    EXPECT_EQ(c.seconds, 200u);
    EXPECT_EQ(c.uploaded, 100u);
    EXPECT_FALSE(Storage.exists(legacyFile(dayOf(1)).c_str()));
    EXPECT_EQ(Storage.files.size(), 3u);
  }
}
TEST_F(DailyReading, MigrationMergesRecoveryCopiesAndResumesCleanup) {
  seedLegacy(dayOf(1), {100, 10});
  seedLegacy(dayOf(1), {120, 0}, ".bak");
  seedLegacy(dayOf(1), {110, 110}, ".tmp");
  seedLegacy(dayOf(31), {99, 0});
  Storage.failNextRemove(legacyFile(dayOf(1), ".bak"));
  Counter c;
  EXPECT_FALSE(read(dayOf(1), c));
  reboot();
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 120u);
  EXPECT_EQ(c.uploaded, 110u);
  // Either copy alone contains the complete migrated month.
  Storage.files.at(monthFile("2026-10", 'a'))->bytes[20] ^= 1;
  ASSERT_TRUE(read(dayOf(31), c));
  EXPECT_EQ(c.seconds, 99u);
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 120u);
}
TEST_F(DailyReading, MigrationRemovesCorruptSiblingsBeforeValidCopies) {
  for (const char* suffix : {"", ".bak", ".tmp"}) {
    Storage.reset();
    reboot();
    seedLegacy(dayOf(1), {100, 20});
    seedLegacy(dayOf(1), {100, 20}, ".bak");
    seedLegacy(dayOf(1), {100, 20}, ".tmp");
    Storage.files.at(legacyFile(dayOf(1), ".tmp"))->bytes[9] ^= 1;
    Storage.failNextRemove(legacyFile(dayOf(1), suffix));
    Counter c;
    EXPECT_FALSE(read(dayOf(1), c));
    reboot();
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 100u);
    EXPECT_EQ(Storage.files.size(), 3u);
  }
}
TEST_F(DailyReading, PreservesUnknownAndUnrecoverableLegacyFormats) {
  seedLegacy(dayOf(1), {100, 20});
  Storage.files.at(legacyFile(dayOf(1)))->bytes[0] = 2;
  Counter c;
  EXPECT_FALSE(read(dayOf(1), c));
  EXPECT_FALSE(write(dayOf(1), {200, 20}));
  EXPECT_TRUE(Storage.exists(legacyFile(dayOf(1)).c_str()));
  Storage.files.at(legacyFile(dayOf(1)))->bytes[0] = 1;
  Storage.files.at(legacyFile(dayOf(1)))->bytes[9] ^= 1;
  EXPECT_FALSE(read(dayOf(1), c));
  EXPECT_FALSE(write(dayOf(1), {200, 20}));
}
TEST_F(DailyReading, MonthlyCorruptionAndFutureVersionsNeverResetHistory) {
  ASSERT_TRUE(write(dayOf(1), {100, 10}));
  ASSERT_TRUE(write(dayOf(1), {200, 20}));
  auto& a = Storage.files.at(monthFile("2026-10", 'a'))->bytes;
  auto& b = Storage.files.at(monthFile("2026-10", 'b'))->bytes;
  b[20] ^= 1;
  Counter c;
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 100u);
  a[20] ^= 1;
  EXPECT_FALSE(read(dayOf(1), c));
  EXPECT_FALSE(write(dayOf(1), {300, 0}));
  a[20] ^= 1;
  b[0] = 3;
  EXPECT_FALSE(read(dayOf(1), c));
  EXPECT_FALSE(write(dayOf(1), {300, 0}));
}
TEST_F(DailyReading, StorageFailuresPreserveExistingCheckpoint) {
  ASSERT_TRUE(write(dayOf(1), {100, 10}));
  faults.failOpenWrite = true;
  EXPECT_FALSE(write(dayOf(1), {200, 20}));
  reboot();
  faults.failReadPath = monthFile("2026-10", 'a');
  EXPECT_FALSE(write(dayOf(1), {200, 20}));
  reboot();
  faults.failSync = true;
  EXPECT_FALSE(write(dayOf(1), {200, 20}));
  reboot();
  Counter c;
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_GE(c.seconds, 100u);
}
TEST_F(DailyReading, RetainsYearsOfReading) {
  std::map<uint32_t, uint32_t> expected;
  for (uint16_t year : {2000, 2024, 2026, 2028, 2099}) {
    for (uint8_t month : {1, 2, 12}) {
      const uint32_t day = readingStatsDayIndex({year, month, daysInMonth(year, month)});
      ASSERT_TRUE(write(day, {100, 0}));
      expected[day] = 100;
    }
  }
  reboot();
  for (const auto& [day, seconds] : expected) {
    Counter c;
    ASSERT_TRUE(read(day, c));
    EXPECT_EQ(c.seconds, seconds);
  }
}
TEST_F(DailyReading, FirstEverCheckpointCanRetryAfterEveryInterruption) {
  for (int cut = 0; cut < 528; ++cut) {
    SCOPED_TRACE(cut);
    Storage.reset();
    reboot();
    faults.bytesUntilFailure = cut;
    EXPECT_FALSE(write(dayOf(1), {100, 0}));
    reboot();
    Counter c;
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 0u);
    ASSERT_TRUE(write(dayOf(1), {100, 0}));
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 100u);
  }
}

static void snapshotWord(std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
  for (int i = 0; i < 4; ++i) bytes[offset + i] = value >> (8 * i);
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < 260; ++i) hash = (hash ^ bytes[i]) * 16777619u;
  for (int i = 0; i < 4; ++i) bytes[260 + i] = hash >> (8 * i);
}
TEST_F(DailyReading, GenerationWrapSelectsNewestSnapshot) {
  ASSERT_TRUE(write(dayOf(1), {100, 0}));
  ASSERT_TRUE(write(dayOf(1), {200, 100}));
  snapshotWord(Storage.files.at(monthFile("2026-10", 'a'))->bytes, 8, UINT32_MAX);
  snapshotWord(Storage.files.at(monthFile("2026-10", 'b'))->bytes, 8, 0);
  Counter c;
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 200u);
  ASSERT_TRUE(write(dayOf(1), {300, 200}));
  reboot();
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 300u);
}
TEST_F(DailyReading, MonthIdentityAndImpossibleRecordsAreValidated) {
  const auto day = readingStatsDayIndex({2028, 2, 29});
  ASSERT_TRUE(write(day, {100, 0}));
  ASSERT_TRUE(write(day, {200, 100}));
  auto& b = Storage.files.at(monthFile("2028-02", 'b'))->bytes;
  const auto original = b;
  snapshotWord(b, 4, day);  // not February 1
  Counter c;
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 100u);
  b = original;
  snapshotWord(b, 12 + 29 * 8, 1);  // February 30
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 100u);
  b = original;
  snapshotWord(b, 12 + 28 * 8 + 4, 201);  // acknowledgment above total
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 100u);
}
TEST_F(DailyReading, BackwardDatesAndMonthBoundariesPreserveEarlierTotals) {
  const auto jan = readingStatsDayIndex({2028, 1, 31});
  const auto feb = readingStatsDayIndex({2028, 2, 1});
  const auto leap = readingStatsDayIndex({2028, 2, 29});
  const auto march = readingStatsDayIndex({2028, 3, 1});
  ASSERT_TRUE(record(march, 60));
  ASSERT_TRUE(record(leap, 60));
  ASSERT_TRUE(record(jan, 60));
  ASSERT_TRUE(record(feb, 60));
  ASSERT_TRUE(flush());
  reboot();
  for (auto day : {jan, feb, leap, march}) {
    Counter c;
    ASSERT_TRUE(read(day, c));
    EXPECT_EQ(c.seconds, 60u);
  }
  Counter c;
  EXPECT_FALSE(read(UINT32_MAX, c));
  EXPECT_FALSE(write(UINT32_MAX, {100, 0}));
}

TEST_F(DailyReading, DamagedLegacyMonthDoesNotBlockUnrelatedReading) {
  const uint32_t oldDay = readingStatsDayIndex({2025, 1, 1});
  seedLegacy(oldDay, {100, 20}, ".tmp");
  Storage.files.at(legacyFile(oldDay, ".tmp"))->bytes.resize(3);
  Counter c;
  EXPECT_FALSE(read(oldDay, c));
  ASSERT_TRUE(record(dayOf(1), 60));
  ASSERT_TRUE(flush());
  reboot();
  ASSERT_TRUE(read(dayOf(1), c));
  EXPECT_EQ(c.seconds, 60u);
  EXPECT_TRUE(Storage.exists(legacyFile(oldDay, ".tmp").c_str()));
}
TEST_F(DailyReading, ReadErrorsNeverOverwriteTheNewerSnapshot) {
  for (bool shortRead : {false, true}) {
    for (size_t offset : {0u, 12u, 20u, 260u}) {
      SCOPED_TRACE(offset);
      Storage.reset();
      reboot();
      ASSERT_TRUE(write(dayOf(1), {100, 10}));
      ASSERT_TRUE(write(dayOf(1), {200, 100}));
      const auto original = Storage.files.at(monthFile("2026-10", 'b'))->bytes;
      const size_t writes = faults.writes;
      faults.readErrorPath = monthFile("2026-10", 'b');
      faults.readErrorAfter = offset;
      faults.shortRead = shortRead;
      Counter c;
      EXPECT_FALSE(read(dayOf(1), c));
      EXPECT_FALSE(write(dayOf(2), {60, 0}));
      EXPECT_EQ(faults.writes, writes);
      EXPECT_EQ(Storage.files.at(monthFile("2026-10", 'b'))->bytes, original);
      reboot();
      ASSERT_TRUE(read(dayOf(1), c));
      EXPECT_EQ(c.seconds, 200u);
      EXPECT_EQ(c.uploaded, 100u);
    }
  }
}
TEST_F(DailyReading, LegacyReadErrorsKeepAllSourcesAndHigherTotals) {
  for (bool shortRead : {false, true}) {
    Storage.reset();
    reboot();
    seedLegacy(dayOf(1), {100, 10});
    seedLegacy(dayOf(1), {200, 100}, ".bak");
    faults.readErrorPath = legacyFile(dayOf(1), ".bak");
    faults.shortRead = shortRead;
    const size_t writes = faults.writes;
    Counter c;
    EXPECT_FALSE(read(dayOf(1), c));
    EXPECT_EQ(faults.writes, writes);
    EXPECT_TRUE(Storage.exists(legacyFile(dayOf(1)).c_str()));
    EXPECT_TRUE(Storage.exists(legacyFile(dayOf(1), ".bak").c_str()));
    reboot();
    ASSERT_TRUE(read(dayOf(1), c));
    EXPECT_EQ(c.seconds, 200u);
    EXPECT_EQ(c.uploaded, 100u);
  }
}

static uint32_t dateDay(uint16_t year, uint8_t month, uint8_t day = 1) {
  return readingStatsDayIndex({year, month, day});
}
static bool hasMonth(const char* month) {
  return Storage.exists(monthFile(month, 'a').c_str()) || Storage.exists(monthFile(month, 'b').c_str());
}
TEST_F(DailyReading, PeriodicCheckpointsWaitForFiveMinutesAndExplicitFlushSavesTheRemainder) {
  const auto day = dayOf(17);
  ASSERT_TRUE(record(day, 299));
  Counter c;
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 0u);
  ASSERT_TRUE(record(day, 1));
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 300u);
  const auto writes = faults.writes;
  ASSERT_TRUE(record(day, 299));
  EXPECT_EQ(faults.writes, writes);
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 300u);
  ASSERT_TRUE(flush());  // Exit/restart/global save bypasses the periodic threshold.
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 599u);
  const auto flushedWrites = faults.writes;
  ASSERT_TRUE(flush());
  EXPECT_EQ(faults.writes, flushedWrites);
}

TEST_F(DailyReading, FailedFiveMinuteCheckpointRetainsAcceptedTimeForExplicitFlush) {
  const auto day = dayOf(17);
  ASSERT_TRUE(record(day, 299));
  faults.failOpenWrite = true;
  ASSERT_TRUE(record(day, 1));
  uint32_t seconds = 0;
  ASSERT_TRUE(secondsFor(day, seconds));
  EXPECT_EQ(seconds, 300u);
  EXPECT_FALSE(flush());
  faults.failOpenWrite = false;
  ASSERT_TRUE(flush());
  Counter c;
  ASSERT_TRUE(read(day, c));
  EXPECT_EQ(c.seconds, 300u);
}

TEST_F(DailyReading, DefersDueCheckpointWhilePagingWithoutLosingAcceptedSeconds) {
  Session s;
  s.start(dt(1, 12), 48);
  ASSERT_TRUE(s.accept(dt(1, 12, 5), 48, 300, 300, false));
  Counter disk;
  ASSERT_TRUE(read(dayOf(1), disk));
  EXPECT_EQ(disk.seconds, 0u);
  s.start(dt(1, 12, 5), 48);
  ASSERT_TRUE(s.accept(dt(1, 12, 5, 10), 48, 10, 310, false));
  ASSERT_TRUE(read(dayOf(1), disk));
  EXPECT_EQ(disk.seconds, 0u);
  faults.failOpenWrite = true;
  EXPECT_FALSE(checkpointIfDue());
  faults.failOpenWrite = false;
  ASSERT_TRUE(checkpointIfDue());
  ASSERT_TRUE(read(dayOf(1), disk));
  EXPECT_EQ(disk.seconds, 310u);
  ASSERT_TRUE(checkpointIfDue());
  EXPECT_EQ(secondsOn(1), 310u);
}
TEST_F(DailyReading, ExplicitFlushBypassesDeferralAcrossMidnight) {
  Session s;
  s.start(dt(1, 23, 59, 45), 48);
  ASSERT_TRUE(s.accept(dt(2, 0, 0, 15), 48, 30, 30, false));
  ASSERT_TRUE(checkpointIfDue());
  Counter disk;
  ASSERT_TRUE(read(dayOf(1), disk));
  EXPECT_EQ(disk.seconds, 0u);
  ASSERT_TRUE(flush());
  EXPECT_EQ(secondsOn(1), 15u);
  EXPECT_EQ(secondsOn(2), 15u);
}
