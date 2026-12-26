#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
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
  // The last 28 days, the oldest first: 0 unread to 3 a lot.
  static constexpr int RECENT_DAYS = 28;
  std::array<uint8_t, RECENT_DAYS> recentLevels{};
  bool allReaders = false;  // the periods hold the server's minutes, every reader's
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
// large figures with its daily average and reading days, its chart, the book being read, the
// all-time totals, the yearly goal and the last 28 days (their own page on the A4). Opened
// from Home's figures with the OrbitInk theme on a touch reader.
class StatisticsActivity final : public Activity {
 public:
  enum class Period : uint8_t { Week, Month, Year, Count };

  StatisticsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const StatisticsData& data)
      : Activity("Statistics", renderer, mappedInput), data(data) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(static_cast<uint32_t>(period)); }

 private:
  // What the shown period adds up to.
  struct Totals {
    uint32_t minutes = 0;
    uint32_t days = 1;
    uint32_t readingDays = 0;  // months, for the year
  };
  Totals periodTotals() const;
  void formatReadingDays(uint32_t count, char* out, size_t size) const;
  void drawPeriod() const;
  void drawChart(int axis, int height) const;
  void drawCurrentBook() const;
  void drawBar(const Rect& bar, bool current) const;
  void drawTotals() const;
  void drawGoal() const;
  void drawNoDate() const;
  void drawFigures() const;
  void drawRecentDays(const Rect& first, int columns) const;
  void drawRecentPage() const;
  bool hasReading() const;  // something was read since the start
  // How far the goal and the book come up when the period is missing.
  int goalShift() const;
  Rect currentBookRect() const;
  // The "Recent activity" link, when the days have a page of their own; empty otherwise.
  Rect recentLinkRect() const;
  const char* sourceLabel() const;
  bool handleNavTap(int x, int y);
  void select(Period next);

  StatisticsData data;
  Period period = Period::Week;
  bool recentPage = false;  // the last 28 days are on screen
  ButtonNavigator buttonNavigator;
};
