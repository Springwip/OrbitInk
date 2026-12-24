#pragma once

#include <array>
#include <cstdint>
#include <string>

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
  // The book being read (Home's current book), for "Reading now"; empty path when none.
  std::string currentPath;
  std::string currentTitle;
  std::string currentAuthor;
  float currentPercent = -1.0f;
};

// "My reading": the period tabs (this week, month or year), the period's reading time in
// large figures with its daily average and reading days, its chart, the book being read,
// then the all-time totals and the yearly goal. Opened
// from Home's figures with the BookOrbit theme on a touch reader.
class StatisticsActivity final : public Activity {
 public:
  enum class Period : uint8_t { Week, Month, Year, Count };

  StatisticsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const StatisticsData& data)
      : Activity("Statistics", renderer, mappedInput), data(data) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void drawPeriod(int extra) const;
  void drawChart(int axis, int height) const;
  void drawTotals(int top) const;
  bool handleNavTap(int x, int y);
  // Where the current book's row starts.
  int bookRowTop() const;
  void select(Period next);

  StatisticsData data;
  Period period = Period::Week;
  std::string currentCover;  // its small cover thumbnail, prepared in onEnter()
  ButtonNavigator buttonNavigator;
};
