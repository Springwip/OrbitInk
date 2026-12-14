#include "BookOrbitHomeReadingData.h"

#include <algorithm>

#include "BookOrbitHomeModel.h"
#include "BookOrbitHomeStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingDailyMinutes.h"

namespace {
constexpr uint16_t kYearLevelSomeMinutes = 20;
constexpr uint16_t kYearLevelLotMinutes = 60;
constexpr uint32_t kForecastPaceDays = 14;
constexpr uint32_t kForecastMinPaceMinutes = 5;
}  // namespace

void BookOrbitHomeReadingData::compute(const BookOrbitHomeSource& data, const BookOrbitHomeSnapshot* snapshot,
                                       const bool showStats, const bool hasToday, const ReadingStatsDateTime& today) {
  streak = 0;
  lastSevenDays = 0;
  yearLevels.fill(0);
  yearCellCount = 0;
  yearDaysRead = 0;
  yearMinutes = 0;
  yearBestMonthMinutes = 0;
  calendarWeekMinutes.fill(0);
  monthDayMinutes.fill(0);
  yearMonthMinutes.fill(0);
  monthLength = 0;
  monthDaysSoFar = 0;
  yearDaysSoFar = 0;
  hasForecast = false;
  longestStreak = data.stats != nullptr ? data.stats->displayLongestReadingStreak() : 0;
  weekdayMinutes.fill(0);
  timeOfDaySeconds.fill(0);
  if (data.stats != nullptr) timeOfDaySeconds = data.stats->timeOfDaySeconds;

  goalCompleted = 0;
  if (snapshot) {
    goalCompleted = snapshot->goalCompleted;
    // Books finished here since the fetch count until the next fetch brings the server's.
    if (hasToday && today.date.year == snapshot->goalYear && data.localFinishedBooks > snapshot->localFinishedAtFetch) {
      goalCompleted += static_cast<int32_t>(data.localFinishedBooks - snapshot->localFinishedAtFetch);
    }
  }

  if (!showStats || data.stats == nullptr || !hasToday) return;
  const GlobalReadingStats& stats = *data.stats;

  // The window starts on a Monday, so the columns are calendar weeks and the last one
  // holds today. Day indexes count from 2000-01-01, where a clock chip that lost its time
  // starts again: in 2000 the window starts before day 0 and yearFirstDay wraps.
  const uint32_t todayIndex = readingStatsDayIndex(today.date);
  const uint32_t daysIntoWeek = readingStatsDayOfWeekIndex(today.date);
  yearFirstDay = todayIndex - daysIntoWeek - (YEAR_WEEKS - 1) * 7u;
  yearCellCount = static_cast<uint16_t>(todayIndex - yearFirstDay + 1);

  ReadingDailyMinutes::Reader daily;
  BookOrbitHomeStore::YearReader server(snapshot);
  if (snapshot) server.preload(yearFirstDay, yearCellCount);
  // Boards with a clock chip also fill these from before the daily file existed.
  for (size_t i = 0; i < timeOfDaySeconds.size(); i++) {
    timeOfDaySeconds[i] = std::max(timeOfDaySeconds[i], daily.timeOfDaySeconds()[i]);
  }

  uint32_t monthKey = 0;
  uint32_t monthMinutes = 0;
  bool monthIsWhole = false;  // the window's first month is cut short: it cannot be the best one
  uint32_t recentMinutes = 0;
  uint16_t run = 0;
  for (uint16_t cell = 0; cell < yearCellCount; cell++) {
    const uint32_t day = yearFirstDay + cell;
    // Compare days through daysAgo only: day itself may have wrapped, and day + 7 with it.
    const uint32_t daysAgo = static_cast<uint32_t>(yearCellCount - 1 - cell);
    if (daysAgo > todayIndex) {  // before 2000-01-01: nothing was read
      run = 0;
      continue;
    }
    // The server's minutes hold every device's reading up to the fetch; this device adds
    // what the snapshot cannot hold yet. Without a snapshot, local reading is all there is.
    const uint16_t minutes =
        snapshot ? static_cast<uint16_t>(std::min<uint32_t>(
                       UINT16_MAX, static_cast<uint32_t>(server.minutes(day)) + daily.pendingMinutes(day)))
                 : daily.minutes(day);
    // A reading day is a day with at least a minute read, as the week total counts it: a
    // book opened for a few seconds sets a day bit in global_stats.bin (10 s floor) but
    // must not start a streak. The bits only stand in when the daily file is missing.
    const bool read = minutes > 0 || (!daily.isValid() && readingHistoryHasDay(stats.readingHistoryAnchorDay,
                                                                               stats.readingHistoryBits, day));

    // Days only known from the history bits were read for an unknown time.
    uint8_t level = 0;
    if (minutes >= kYearLevelLotMinutes) {
      level = 3;
    } else if (minutes >= kYearLevelSomeMinutes) {
      level = 2;
    } else if (read) {
      level = 1;
    }
    yearLevels[cell / 4] |= static_cast<uint8_t>(level << ((cell % 4) * 2));
    if (read) yearDaysRead++;
    yearMinutes += minutes;

    const uint32_t weekday = (daysIntoWeek + 7u - daysAgo % 7u) % 7u;
    weekdayMinutes[weekday] += minutes;

    // A streak survives today until today is over.
    if (read) {
      run++;
      longestStreak = std::max(longestStreak, run);
    } else if (daysAgo != 0) {
      run = 0;
    }

    ReadingStatsDate date;
    if (readingStatsDateFromDayIndex(day, date)) {
      // The calendar periods of the Statistics screen.
      if (daysAgo <= daysIntoWeek) {
        calendarWeekMinutes[daysIntoWeek - daysAgo] = minutes;
      }
      if (date.year == today.date.year) {
        yearMonthMinutes[date.month - 1] += minutes;
        if (date.month == today.date.month) monthDayMinutes[date.day - 1] = minutes;
      }
      const uint32_t key = date.year * 12u + date.month;
      if (key != monthKey) {
        if (monthIsWhole) yearBestMonthMinutes = std::max(yearBestMonthMinutes, monthMinutes);
        monthIsWhole = monthKey != 0 || date.day == 1;
        monthKey = key;
        monthMinutes = 0;
      }
      monthMinutes += minutes;
    }

    if (daysAgo < 7u) {
      const size_t slot = 6u - daysAgo;
      if (read) lastSevenDays |= static_cast<uint8_t>(1u << slot);
    }
    if (daysAgo < kForecastPaceDays) recentMinutes += minutes;
  }
  if (monthIsWhole) yearBestMonthMinutes = std::max(yearBestMonthMinutes, monthMinutes);
  streak = run;
  if (snapshot) {
    longestStreak = std::max(longestStreak, static_cast<uint16_t>(snapshot->longestStreak));
    // What the server counted is only still true on the day it was counted.
    if (snapshot->fetchDay == todayIndex) {
      streak = std::max(streak, static_cast<uint16_t>(snapshot->currentStreak));
      lastSevenDays |= snapshot->lastSevenDays;
    }
  }

  // Same forecast as BookOrbit's plugin: the last two weeks' pace, at least five minutes
  // a day, so a book read in one sitting does not forecast as ending today forever.
  if (data.currentBookStats != nullptr && !data.books->empty() && !data.currentBookStats->isCompleted &&
      data.currentBookStats->estimatedTimeLeft(data.currentBookProgress, estimatedSecondsLeft)) {
    dailyPaceMinutes = std::max<uint32_t>(kForecastMinPaceMinutes, recentMinutes / kForecastPaceDays);
    const uint32_t minutesLeft = (estimatedSecondsLeft + 30u) / 60u;
    finishDate = today.date;
    addDaysToReadingStatsDate(finishDate,
                              static_cast<int>((minutesLeft + dailyPaceMinutes - 1) / dailyPaceMinutes) - 1);
    hasForecast = finishDate.isValid();
  }

  // How many days the periods have had so far, today included.
  monthDaysSoFar = today.date.day;
  ReadingStatsDate next = today.date;
  monthLength = today.date.day;
  for (int i = 0; i < 31; i++) {
    addDaysToReadingStatsDate(next, 1);
    if (!next.isValid() || next.month != today.date.month) break;
    monthLength = next.day;
  }
  ReadingStatsDate newYear{today.date.year, 1, 1};
  // The 52-week window can start after January 1 in the last days of December: the year
  // then covers only the days the window holds, and its average divides by those.
  const uint32_t newYearIndex = std::max(readingStatsDayIndex(newYear), yearFirstDay);
  yearDaysSoFar = static_cast<uint16_t>(todayIndex - newYearIndex + 1);
}
