#include <HalClock.h>
#include <HalStorage.h>
#include <ReadingDailyMinutes.h>
#include <gtest/gtest.h>

namespace {
constexpr char PATH[] = "/.orbitink/daily_minutes.bin";
constexpr size_t FILE_SIZE = 28 + ReadingDailyMinutes::DAYS * 4;  // day totals, then pending times

ReadingStatsDateTime at(const uint16_t year, const uint8_t month, const uint8_t day, const uint8_t hour,
                        const uint8_t minute = 0) {
  ReadingStatsDateTime dateTime;
  dateTime.date.year = year;
  dateTime.date.month = month;
  dateTime.date.day = day;
  dateTime.hour = hour;
  dateTime.minute = minute;
  return dateTime;
}

uint32_t dayOf(const uint16_t year, const uint8_t month, const uint8_t day) {
  return readingStatsDayIndex(at(year, month, day, 0).date);
}

uint16_t minutesOn(const uint32_t dayIndex) {
  ReadingDailyMinutes::Reader reader;
  return reader.minutes(dayIndex);
}

// The day total in seconds, read from the file's 10 s units: minutes() floors each day on
// its own, so only the units show that a span split at midnight lost nothing.
uint32_t secondsOn(const uint32_t dayIndex) {
  constexpr size_t HEADER_SIZE = 28;
  const std::vector<uint8_t>* bytes = Storage.bytes(PATH);
  if (bytes == nullptr || bytes->size() != FILE_SIZE) return 0;
  const size_t offset = HEADER_SIZE + (dayIndex % ReadingDailyMinutes::DAYS) * 2;
  return ((*bytes)[offset] | ((*bytes)[offset + 1] << 8)) * 10u;
}

uint16_t pendingOn(const uint32_t dayIndex) {
  ReadingDailyMinutes::Reader reader;
  return reader.pendingMinutes(dayIndex);
}
}  // namespace

class ReadingDailyMinutesTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    halClock.systemClockSet = true;
    halClock.chipSet = false;
  }

  static void setChip(const uint16_t year, const uint8_t month, const uint8_t day, const uint8_t hour,
                      const uint8_t minute) {
    halClock.chipSet = true;
    halClock.chipYear = year;
    halClock.chipMonth = month;
    halClock.chipDay = day;
    halClock.chipHour = hour;
    halClock.chipMinute = minute;
  }
};

TEST_F(ReadingDailyMinutesTest, RecordsMinutesOnTheDayTheyWereRead) {
  const auto start = at(2026, 10, 19, 20);
  ReadingDailyMinutes::record(&start, 600);
  ReadingDailyMinutes::record(&start, 300);

  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 15);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 18)), 0);
  ASSERT_NE(Storage.bytes(PATH), nullptr);
  EXPECT_EQ(Storage.bytes(PATH)->size(), FILE_SIZE);
}

TEST_F(ReadingDailyMinutesTest, AnHourBoundaryLosesNoSeconds) {
  // 120 s from 20:59:25: 35 s before 21:00 and 85 s after, which counted 110 s (1 minute)
  // when each part was cut to 10 s units on its own. CI met it at 04:01:25.
  auto start = at(2026, 10, 19, 20, 59);
  start.second = 25;
  ReadingDailyMinutes::record(&start, 120);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 2);
}

TEST_F(ReadingDailyMinutesTest, ShortSpansAreNotRoundedAway) {
  const auto start = at(2026, 10, 19, 20);
  for (int i = 0; i < 6; i++) ReadingDailyMinutes::record(&start, 30);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 3);
}

TEST_F(ReadingDailyMinutesTest, SplitsASpanAtMidnight) {
  const auto start = at(2026, 10, 19, 23, 50);
  ReadingDailyMinutes::record(&start, 30 * 60);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 20)), 20);
}

TEST_F(ReadingDailyMinutesTest, CountsSecondsPerTimeOfDay) {
  const auto evening = at(2026, 10, 19, 19);
  ReadingDailyMinutes::record(&evening, 1200);
  const auto morning = at(2026, 10, 20, 8);
  ReadingDailyMinutes::record(&morning, 600);

  ReadingDailyMinutes::Reader reader;
  const auto& buckets = reader.timeOfDaySeconds();
  EXPECT_EQ(buckets[static_cast<size_t>(readingTimeBucketForHour(19))], 1200u);
  EXPECT_EQ(buckets[static_cast<size_t>(readingTimeBucketForHour(8))], 600u);
}

TEST_F(ReadingDailyMinutesTest, AWindowThatMovedOnForgetsTheDaysItLeft) {
  const auto first = at(2025, 1, 1, 10);
  ReadingDailyMinutes::record(&first, 600);
  const uint32_t firstDay = dayOf(2025, 1, 1);

  // Exactly one window later, in steps: the same slot, which must not still hold the
  // old minutes.
  for (const size_t days : {ReadingDailyMinutes::DAYS / 2, ReadingDailyMinutes::DAYS - 1, ReadingDailyMinutes::DAYS}) {
    ReadingStatsDateTime next = first;
    addDaysToReadingStatsDate(next.date, static_cast<int>(days));
    ReadingDailyMinutes::record(&next, 60);
  }

  EXPECT_EQ(minutesOn(firstDay), 0);
  EXPECT_EQ(minutesOn(firstDay + ReadingDailyMinutes::DAYS), 1);
}

TEST_F(ReadingDailyMinutesTest, ADayStillInTheWindowCanBeAddedLater) {
  const auto today = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&today, 600);
  const auto earlier = at(2026, 10, 10, 10);
  ReadingDailyMinutes::record(&earlier, 300);

  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 10)), 5);
}

TEST_F(ReadingDailyMinutesTest, AClockCorrectedBackPastTheWindowStartsOverOnTheSecondDay) {
  const auto badDate = at(2030, 1, 1, 10);
  ReadingDailyMinutes::record(&badDate, 600);

  const auto corrected = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&corrected, 300);
  ReadingDailyMinutes::record(&corrected, 300);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 0);
  EXPECT_EQ(minutesOn(dayOf(2030, 1, 1)), 10);

  const auto nextDay = at(2026, 10, 20, 10);
  ReadingDailyMinutes::record(&nextDay, 300);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 20)), 5);
  EXPECT_EQ(minutesOn(dayOf(2030, 1, 1)), 0);
}

TEST_F(ReadingDailyMinutesTest, OneFarDateDoesNotEmptyTheYear) {
  const auto today = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&today, 600);

  for (const uint16_t year : {uint16_t{2028}, uint16_t{2099}, uint16_t{2024}}) {
    auto wrong = at(year, 2, 3, 23, 59);
    ReadingDailyMinutes::record(&wrong, 120);  // also runs into the next day
    EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10) << year;
  }
  const auto tomorrow = at(2026, 10, 20, 10);
  ReadingDailyMinutes::record(&tomorrow, 300);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 20)), 5);
}

TEST_F(ReadingDailyMinutesTest, ALongBreakIsConfirmedByASecondDay) {
  const auto before = at(2026, 1, 10, 10);
  ReadingDailyMinutes::record(&before, 600);
  const auto back = at(2027, 6, 1, 10);
  ReadingDailyMinutes::record(&back, 600);
  const auto nextDay = at(2027, 6, 2, 10);
  ReadingDailyMinutes::record(&nextDay, 600);
  EXPECT_EQ(minutesOn(dayOf(2027, 6, 2)), 10);
}

// A clock chip that lost its time reads 2000-01-01, where day indexes start.
TEST_F(ReadingDailyMinutesTest, AClockResetTo2000LeavesTheYearAlone) {
  const auto before = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&before, 600);
  for (const uint8_t day : {uint8_t{1}, uint8_t{2}, uint8_t{3}}) {
    const auto afterReset = at(2000, 1, day, 10);
    ReadingDailyMinutes::record(&afterReset, 300);
  }
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
}

// A reader whose clock was never set counts from 2000; the first real date takes over.
TEST_F(ReadingDailyMinutesTest, AClockNeverSetStillCounts) {
  const auto unset = at(2000, 1, 3, 10);
  ReadingDailyMinutes::record(&unset, 300);
  EXPECT_EQ(minutesOn(dayOf(2000, 1, 3)), 5);
  const auto set = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&set, 600);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
}

TEST_F(ReadingDailyMinutesTest, ACardErrorDoesNotReplaceTheFile) {
  const auto start = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&start, 600);
  const std::vector<uint8_t> before = *Storage.bytes(PATH);

  HalFile::failReads = true;
  ReadingDailyMinutes::record(&start, 600);
  HalFile::failReads = false;
  EXPECT_EQ(*Storage.bytes(PATH), before);

  Storage.failOpens = true;
  ReadingDailyMinutes::record(&start, 600);
  Storage.failOpens = false;
  ASSERT_NE(Storage.bytes(PATH), nullptr);
  EXPECT_EQ(*Storage.bytes(PATH), before);
}

TEST_F(ReadingDailyMinutesTest, WithoutAStartTheSpanEndsNow) {
  // Clock chip at 00:01: the 120 s just read started at 23:59 the day before.
  setChip(2026, 10, 20, 0, 1);
  ReadingDailyMinutes::record(nullptr, 120);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 1);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 20)), 1);
}

TEST_F(ReadingDailyMinutesTest, WithoutAStartOrAChipTheSystemClockEndsTheSpan) {
  // Reads the host's real clock, so the split between days depends on when the test runs;
  // the seconds summed over the days around now do not.
  ReadingStatsDateTime now;
  ASSERT_TRUE(getCurrentLocalReadingStatsDateTimeAnyClock(now));
  ReadingDailyMinutes::record(nullptr, 120);
  const uint32_t today = readingStatsDayIndex(now.date);
  EXPECT_EQ(secondsOn(today - 1) + secondsOn(today) + secondsOn(today + 1), 120u);
}

TEST_F(ReadingDailyMinutesTest, EveryStartSecondOfAnHourKeepsTheWholeSpan) {
  // Every start second of an hour, and of the hour before midnight: the units the span
  // reaches are kept whatever the hour or day boundaries cut (120 s = 12 units, 61 s = 6).
  for (const uint8_t hour : {uint8_t{20}, uint8_t{23}}) {
    for (const uint32_t seconds : {120u, 61u}) {
      for (uint32_t startSecond = 0; startSecond < 3600; startSecond++) {
        Storage.reset();
        auto start = at(2026, 10, 19, hour, static_cast<uint8_t>(startSecond / 60));
        start.second = static_cast<uint8_t>(startSecond % 60);
        ReadingDailyMinutes::record(&start, seconds);
        const uint32_t kept = secondsOn(dayOf(2026, 10, 19)) + secondsOn(dayOf(2026, 10, 20));
        ASSERT_EQ(kept, seconds / 10 * 10) << "hour " << int(hour) << " start " << startSecond << " span " << seconds;
        if (hour == 20) {
          ASSERT_EQ(minutesOn(dayOf(2026, 10, 19)), seconds / 60) << "start " << startSecond << " span " << seconds;
        }
      }
    }
  }
}

TEST_F(ReadingDailyMinutesTest, WithoutAnyClockNothingIsRecorded) {
  halClock.systemClockSet = false;
  ReadingDailyMinutes::record(nullptr, 600);
  EXPECT_FALSE(Storage.exists(PATH));
}

TEST_F(ReadingDailyMinutesTest, AFileOfAnotherSizeIsReplaced) {
  HalFile file = Storage.open(PATH, O_RDWR | O_CREAT);
  const uint8_t junk[16] = {};
  file.write(junk, sizeof(junk));
  file.close();

  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 0);
  const auto start = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&start, 600);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 10);
  EXPECT_EQ(Storage.bytes(PATH)->size(), FILE_SIZE);
}

TEST_F(ReadingDailyMinutesTest, ResetForgetsEverything) {
  const auto start = at(2026, 10, 19, 10);
  ReadingDailyMinutes::record(&start, 600);
  EXPECT_TRUE(ReadingDailyMinutes::reset());
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 0);
  EXPECT_TRUE(ReadingDailyMinutes::reset());
}

TEST_F(ReadingDailyMinutesTest, RecordedReadingIsPendingUntilARebuild) {
  const auto start = at(2026, 10, 19, 20);
  ReadingDailyMinutes::record(&start, 1800);
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 19)), 30);

  {
    // A new snapshot holds all but 10 minutes of it.
    ReadingDailyMinutes::PendingRebuild rebuild;
    rebuild.add(dayOf(2026, 10, 19), 600);
  }
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 19)), 10);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 30);

  ReadingDailyMinutes::record(&start, 300);
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 19)), 15);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 19)), 35);
}

TEST_F(ReadingDailyMinutesTest, ARebuildClearsEveryDayItIsNotGiven) {
  const auto monday = at(2026, 10, 19, 20);
  ReadingDailyMinutes::record(&monday, 600);
  const auto tuesday = at(2026, 10, 20, 20);
  ReadingDailyMinutes::record(&tuesday, 600);

  {
    ReadingDailyMinutes::PendingRebuild rebuild;
  }

  EXPECT_EQ(pendingOn(dayOf(2026, 10, 19)), 0);
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 20)), 0);
  EXPECT_EQ(minutesOn(dayOf(2026, 10, 20)), 10);
}

TEST_F(ReadingDailyMinutesTest, ARebuildSkipsDaysOutOfTheWindow) {
  const auto today = at(2026, 10, 19, 20);
  ReadingDailyMinutes::record(&today, 600);
  {
    ReadingDailyMinutes::PendingRebuild rebuild;
    rebuild.add(dayOf(2026, 10, 20), 600);                              // after the newest day written
    rebuild.add(dayOf(2026, 10, 19) - ReadingDailyMinutes::DAYS, 600);  // same slot, a window ago
  }
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 19)), 0);
  EXPECT_EQ(pendingOn(dayOf(2026, 10, 20)), 0);
}

TEST_F(ReadingDailyMinutesTest, AWindowThatMovedOnForgetsPendingTimeToo) {
  const auto first = at(2025, 1, 1, 10);
  ReadingDailyMinutes::record(&first, 600);
  for (const size_t days : {ReadingDailyMinutes::DAYS / 2, ReadingDailyMinutes::DAYS - 1, ReadingDailyMinutes::DAYS}) {
    ReadingStatsDateTime next = first;
    addDaysToReadingStatsDate(next.date, static_cast<int>(days));
    ReadingDailyMinutes::record(&next, 60);
  }

  EXPECT_EQ(pendingOn(dayOf(2025, 1, 1) + ReadingDailyMinutes::DAYS), 1);
}

TEST_F(ReadingDailyMinutesTest, ARebuildWithoutAFileCreatesNone) {
  {
    ReadingDailyMinutes::PendingRebuild rebuild;
  }
  EXPECT_FALSE(Storage.exists(PATH));
}

TEST_F(ReadingDailyMinutesTest, OneReaderServesEveryDayOfTheWindow) {
  // Ten minutes and more on each of 40 days, the last of them the newest.
  const uint32_t last = dayOf(2026, 10, 19);
  for (uint32_t i = 0; i < 40; i++) {
    ReadingStatsDateTime start;
    ASSERT_TRUE(readingStatsDateFromDayIndex(last - 39 + i, start.date));
    start.hour = 12;
    ReadingDailyMinutes::record(&start, 600 + i * 60);
  }
  {
    ReadingDailyMinutes::PendingRebuild rebuild;
    rebuild.add(last, 120);
  }

  ReadingDailyMinutes::Reader reader;
  for (uint32_t day = last - ReadingDailyMinutes::DAYS - 5; day <= last + 5; day++) {
    const bool recorded = day <= last && last - day < 40;
    const uint16_t expected = recorded ? static_cast<uint16_t>(10 + (day - (last - 39))) : 0;
    EXPECT_EQ(reader.minutes(day), expected) << day;
    EXPECT_EQ(reader.pendingMinutes(day), day == last ? 2 : 0) << day;
    EXPECT_EQ(reader.minutes(day), minutesOn(day)) << day;
  }
}
