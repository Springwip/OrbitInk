#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>

// Periodic persistence uses accepted reading time; explicit exit/restart saves bypass this interval.
constexpr uint32_t READING_STATS_CHECKPOINT_SECONDS = 5 * 60;

constexpr size_t READING_TIME_BUCKET_COUNT = 4;
constexpr size_t READING_DAY_OF_WEEK_COUNT = 7;
constexpr size_t READING_HISTORY_DAYS = 730;
constexpr size_t READING_HISTORY_BYTES = (READING_HISTORY_DAYS + 7) / 8;

enum class ReadingTimeBucket : uint8_t { Morning = 0, Afternoon, Evening, Night };

struct ReadingStatsDate {
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t day = 0;

  bool isValid() const;
  void clear();
};

struct ReadingStatsDateTime {
  ReadingStatsDate date;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t second = 0;

  bool isValid() const;
};

bool isLeapYear(uint16_t year);
uint8_t daysInMonth(uint16_t year, uint8_t month);
bool isValidReadingStatsDate(const ReadingStatsDate& date);
int compareReadingStatsDate(const ReadingStatsDate& lhs, const ReadingStatsDate& rhs);
void addDaysToReadingStatsDate(ReadingStatsDate& date, int delta);
void addSecondsToReadingStatsDateTime(ReadingStatsDateTime& dt, uint32_t seconds);
uint32_t readingStatsDayIndex(const ReadingStatsDate& date);
bool readingStatsDateFromDayIndex(uint32_t dayIndex, ReadingStatsDate& outDate);
uint8_t readingStatsDayOfWeekIndex(const ReadingStatsDate& date);  // Monday = 0
ReadingTimeBucket readingTimeBucketForHour(uint8_t hour);
bool getCurrentLocalDailyReadingDateTime(ReadingStatsDateTime& outDateTime);
bool getCurrentLocalReadingStatsDateTime(ReadingStatsDateTime& outDateTime);
// Also answers from the system clock a board without a clock chip sets over Wi-Fi, which
// the function above ignores. False until that clock is set.
bool getCurrentLocalReadingStatsDateTimeAnyClock(ReadingStatsDateTime& outDateTime);
// A UTC time in the local time zone of the setting the function above applies.
bool readingStatsDateTimeFromUtc(time_t utc, ReadingStatsDateTime& outDateTime);
uint16_t readingSpanDaysInclusive(const ReadingStatsDate& start, const ReadingStatsDate& end);
uint16_t readingSpanDaysElapsed(const ReadingStatsDate& start, const ReadingStatsDate& end);
void formatReadingStatsShortDate(const ReadingStatsDate& date, char* buf, size_t len);
void formatReadingStatsMonthToken(const ReadingStatsDate& date, char* buf, size_t len);
void formatCompactReadingDuration(uint32_t seconds, char* buf, size_t len);

void recordReadingSpanIntoBuckets(std::array<uint32_t, READING_TIME_BUCKET_COUNT>& timeOfDaySeconds,
                                  std::array<uint32_t, READING_DAY_OF_WEEK_COUNT>& dayOfWeekSeconds,
                                  const ReadingStatsDateTime& localStart, uint32_t seconds);
void markReadingHistoryDay(uint32_t& anchorDay, std::array<uint8_t, READING_HISTORY_BYTES>& bits, uint32_t dayIndex);
void recordReadingSpanIntoHistory(uint32_t& anchorDay, std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                                  const ReadingStatsDateTime& localStart, uint32_t seconds);
void mergeReadingHistory(uint32_t& targetAnchorDay, std::array<uint8_t, READING_HISTORY_BYTES>& targetBits,
                         uint32_t sourceAnchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& sourceBits);
bool readingHistoryHasDay(uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                          uint32_t dayIndex);
uint16_t computeReadingHistoryLongestStreak(uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits);
uint16_t computeReadingHistoryCurrentStreak(uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                                            const ReadingStatsDate* today);

// The reader's shared active-page gate: a stopped timer or an entire idle span contributes nothing.
bool readingStatsIntervalSeconds(uint32_t nowMs, uint32_t shownAtMs, uint32_t idleSeconds, uint32_t& seconds);

// Seconds of one page view sent to BookOrbit (field log J2, KOReader's statistics rule so the
// server counts the reader like the KOReader devices): a view under 5 s is skipped, a longer
// one is rounded to the nearest second and capped at 120 s. Local statistics keep the user's
// idle threshold (readingStatsIntervalSeconds).
constexpr uint32_t BOOKORBIT_PAGE_MIN_SECONDS = 5;
constexpr uint32_t BOOKORBIT_PAGE_MAX_SECONDS = 120;
// seconds: the time counted for the page (KOReader's 5 s floor and 120 s cap); shownSeconds,
// when given: how long the page really stayed on screen, rounded, which dates the event.
bool bookOrbitPageSeconds(uint32_t elapsedMs, uint32_t& seconds, uint32_t* shownSeconds = nullptr);
// Start of a page event: when the page appeared, from its real time on screen (KOReader
// keeps the real display time; only the counted duration is capped).
inline uint32_t bookOrbitPageStart(const uint32_t nowEpoch, const uint32_t shownSeconds) {
  return nowEpoch > shownSeconds ? nowEpoch - shownSeconds : nowEpoch;
}
// Page number of an event, out of `scale`: how far the book is read at the end of the page. The
// first page of the book is page 1, as on KOReader: BookOrbit takes a sitting that starts there
// for the start of a new read.
constexpr uint16_t bookOrbitEventPage(const float overallProgress, const bool openingPage, const uint16_t scale) {
  const auto page = static_cast<uint16_t>(overallProgress * scale + 0.5f);
  return openingPage && page < scale ? uint16_t{1} : page;
}

// Validate a measured page interval against its captured local wall times.
// Reject unavailable clocks, timezone changes, and clock corrections.
bool isValidReadingStatsInterval(const ReadingStatsDateTime& start, const ReadingStatsDateTime& end,
                                 uint8_t startOffset, uint8_t endOffset, uint32_t seconds);
