#pragma once

// What a battery level means for the UI and the sleep policies, kept apart from the HAL so a
// native test covers it (BAT-t). "Unknown" is a silent fuel gauge on an EEGO A4 whose SD card
// is powered by GPIO6 (SDK-1-b): it is never shown as 0 % and never blocks a sync.

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace battery_level {

// Any value above 100 reads as unknown; this is the one the app passes around.
constexpr uint16_t UNKNOWN = 0xFFFF;

constexpr uint16_t shown(const bool known, const uint16_t percent) { return known ? percent : UNKNOWN; }

// "57%", or "-" for an unknown level.
inline void format(char* out, const size_t size, const uint16_t percent) {
  if (percent > 100) {
    snprintf(out, size, "-");
  } else {
    snprintf(out, size, "%u\xC2\xA0%%", static_cast<unsigned>(percent));
  }
}

// BookOrbit sync before sleep: only a known low level on battery stops it.
enum class SleepSync : uint8_t { Sync, SyncUnknownLevel, TooLow };
constexpr SleepSync sleepSync(const bool known, const uint16_t percent, const bool usbConnected,
                              const uint16_t minPercent) {
  return !known ? SleepSync::SyncUnknownLevel
                : (percent < minPercent && !usbConnected ? SleepSync::TooLow : SleepSync::Sync);
}

}  // namespace battery_level
