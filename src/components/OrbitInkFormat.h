#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

// The R3 rules for the values the OrbitInk screens print, apart from any drawing so the
// native tests can check them.
namespace OrbitInkFormat {
// The battery's filled segments, the same in the menus and in the reader's status bar
// (docs/interface-concept/icons/battery.md): up to 10 % none, 11-40 % one, 41-70 % two,
// 71-100 % three. An empty shell means a low battery. A reading above 100 is unknown.
constexpr int batterySegments(const int percent) {
  return percent <= 10 ? 0 : percent <= 40 ? 1 : percent <= 70 ? 2 : 3;
}
constexpr bool batteryKnown(const int percent) { return percent >= 0 && percent <= 100; }

// R3 durations: "0 h", "45 min", "3 h", "5 h 08".
inline void duration(const uint32_t minutes, char* out, const size_t size) {
  if (minutes == 0) {
    snprintf(out, size, "0 h");
  } else if (minutes < 60) {
    snprintf(out, size, "%lu min", static_cast<unsigned long>(minutes));
  } else if (minutes % 60 == 0) {
    snprintf(out, size, "%lu h", static_cast<unsigned long>(minutes / 60));
  } else {
    snprintf(out, size, "%lu h %02lu", static_cast<unsigned long>(minutes / 60),
             static_cast<unsigned long>(minutes % 60));
  }
}

// The same rules from seconds, rounded to the minute; under a minute of reading is
// "< 1 min", not "0 h".
inline void durationSeconds(const uint32_t seconds, char* out, const size_t size) {
  if (seconds > 0 && seconds < 60) {
    snprintf(out, size, "< 1 min");
    return;
  }
  duration((seconds + 30u) / 60u, out, size);
}

// The decimal separator of the interface language: a point in English, a comma otherwise.
inline char decimalSeparator(const char* languageCode) {
  return !languageCode || (languageCode[0] == 'E' && languageCode[1] == 'N' && languageCode[2] == '\0') ? '.' : ',';
}

// A value kept in tenths, with one decimal: 12 -> "1.2" (or "1,2").
inline void tenths(const uint32_t value, const char separator, char* out, const size_t size) {
  snprintf(out, size, "%lu%c%lu", static_cast<unsigned long>(value / 10u), separator,
           static_cast<unsigned long>(value % 10u));
}
}  // namespace OrbitInkFormat
