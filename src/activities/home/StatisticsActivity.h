#pragma once

#include <array>
#include <cstdint>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// What the R3 Statistics screen shows, copied from Home's model when it opens so the
// screen reads no file: the calendar periods' minutes and the all-time totals.
struct StatisticsData {
  bool hasToday = false;  // the clock knows the date: without it there are no periods
  uint8_t weekDaysSoFar = 0;
  uint8_t monthLength = 0;
  uint8_t monthDaysSoFar = 0;
  uint8_t month = 0;  // 1-12
  uint16_t yearDaysSoFar = 0;
  std::array<uint16_t, 7> weekMinutes{};
  std::array<uint16_t, 31> monthMinutes{};
  std::array<uint32_t, 12> yearMinutes{};
  // All time: GlobalReadingStats keeps totals, not totals per period.
  uint32_t finishedBooks = 0;
  uint32_t pagesRead = 0;
  uint32_t sessions = 0;
  uint32_t readingSeconds = 0;
  uint16_t bestStreak = 0;
  // The server's yearly goal; goalBooks 0 when none is set.
  int32_t goalCompleted = 0;
  int16_t goalBooks = 0;
};

// R3 04-statistics: Week / Month / Year, the period's reading time and daily average,
// its chart on a real scale, the finished books and pages, and the annual goal. Opened
// from Home's week and streak cards with the BookOrbit theme on a touch reader.
class StatisticsActivity final : public Activity {
 public:
  enum class Period : uint8_t { Week, Month, Year, Count };

  StatisticsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const StatisticsData& data)
      : Activity("Statistics", renderer, mappedInput), data(data) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void drawChart() const;
  void select(Period next);

  StatisticsData data;
  Period period = Period::Week;
  ButtonNavigator buttonNavigator;
};
