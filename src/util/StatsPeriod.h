#pragma once

#include <cstdint>

// Period arithmetic shared by the Home week tile and the Statistics screen, kept free of
// UI and storage dependencies so host tests cover the same rules.
namespace StatsPeriod {

// Index (0 = Monday) of the day to emphasize, or -1 when the date is unknown: without a
// date no day is "today", so no bar is highlighted.
constexpr int highlightedDay(const bool hasToday, const int dayOfWeek) {
  return hasToday && dayOfWeek >= 0 && dayOfWeek < 7 ? dayOfWeek : -1;
}

// Days of the calendar week counted so far, Monday to today. Without a date the whole
// week counts, so the average never divides by a guessed day.
constexpr uint32_t weekDaysSoFar(const int highlightedDayIndex) {
  return highlightedDayIndex >= 0 && highlightedDayIndex < 7 ? static_cast<uint32_t>(highlightedDayIndex) + 1u : 7u;
}

// Rounded average per day; a period always counts at least one day.
constexpr uint32_t averagePerDay(const uint32_t total, const uint32_t days) {
  const uint32_t divisor = days == 0 ? 1u : days;
  return (total + divisor / 2u) / divisor;
}

}  // namespace StatsPeriod
