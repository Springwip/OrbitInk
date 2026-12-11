#pragma once

#include <cstddef>
#include <cstdint>

// What a reader hands over when it closes, for the session summary shown over Home
// (lot 4, "Bilan de session"). Plain scalars in static RAM: no allocation, nothing on
// the card. The reader that opens next, or the sleep screen, drops a summary not shown.
namespace SessionSummary {

struct Data {
  char title[96] = "";
  uint32_t seconds = 0;          // reading time counted by the statistics in this session
  uint32_t pages = 0;            // forward pages read (after the statistics' dwell time)
  int16_t startPercentX10 = -1;  // book progress when the session's first page showed, 0..1000
  int16_t endPercentX10 = -1;    // book progress when the reader closed
  uint32_t timeLeftSeconds = 0;  // the reader's estimate for the rest of the book, 0 unknown
  bool finished = false;         // the book is marked finished
};

// A session is worth a summary from one counted minute of reading, the floor at which
// the statistics count a session (commitReadingSession).
constexpr uint32_t kMinimumSeconds = 60;

bool worthShowing(const Data& data);

// Book progress in tenths of a percent from a 0..100 percentage, clamped.
int16_t percentX10(float percent);

// "32%", or "4.5%" under ten percent, as the reader's own progress labels.
void formatPercent(int16_t percentX10, char* out, size_t size);

// Keeps `data` for the next Home visit when it is worth showing; otherwise drops any
// summary already waiting.
void offer(const Data& data);
bool pending();
// Copies and clears the waiting summary; false when there is none.
bool take(Data& out);
void clear();

}  // namespace SessionSummary
