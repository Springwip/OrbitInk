#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

// The R3 rules for the values the OrbitInk screens print, apart from any drawing so the
// native tests can check them.
namespace OrbitInkFormat {
// The filled pixels of a battery gauge `width` pixels wide, the same in the menus and in the
// reader's status bar (docs/interface-concept/icons/battery.md): proportional to the level,
// nothing at 0 % and at least one pixel above. A reading above 100 is unknown.
constexpr int batteryFill(const int percent, const int width) {
  if (percent <= 0) return 0;
  const int fill = (width * percent + 50) / 100;
  return fill < 1 ? 1 : fill > width ? width : fill;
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

// File sizes, with the unit's name and the separator of the interface language.
struct ByteUnits {
  const char* mega;
  const char* kilo;
  char separator;
};
constexpr uint64_t kMegabyte = 1024 * 1024;

// The figure alone: one decimal in megabytes, none in kilobytes, where only 0 byte is "0".
inline void byteFigure(const uint64_t bytes, const bool mega, const char separator, char* out, const size_t size) {
  if (mega) {
    tenths(static_cast<uint32_t>((bytes * 10 + kMegabyte / 2) / kMegabyte), separator, out, size);
  } else {
    const uint64_t kilo = (bytes + 512) / 1024;
    snprintf(out, size, "%lu", static_cast<unsigned long>(kilo == 0 && bytes > 0 ? 1 : kilo));
  }
}

// "48.3 MB", "26 KB".
inline void byteSize(const uint64_t bytes, const ByteUnits& units, char* out, const size_t size) {
  const bool mega = bytes >= kMegabyte;
  char figure[16];
  byteFigure(bytes, mega, units.separator, figure, sizeof(figure));
  snprintf(out, size, "%s\xC2\xA0%s", figure, mega ? units.mega : units.kilo);
}

// "21.0 / 48.3 MB": both figures in the unit of the total.
inline void byteSizes(const uint64_t done, const uint64_t total, const ByteUnits& units, char* out, const size_t size) {
  char figure[16];
  char whole[24];
  byteFigure(done, total >= kMegabyte, units.separator, figure, sizeof(figure));
  byteSize(total, units, whole, sizeof(whole));
  snprintf(out, size, "%s / %s", figure, whole);
}
}  // namespace OrbitInkFormat
