#pragma once

#include <cstdint>

// When the boot opens the rescue screen (the SD card firmware picker) instead of the usual
// one: Up and Power held together, or a firmware that keeps crashing before it is usable.
// It never changes the firmware by itself.
namespace BootRescue {

constexpr uint32_t CRASHES_BEFORE_RESCUE = 3;
// A boot that has run this long is a working one: a later crash starts a new count.
constexpr uint32_t WORKING_AFTER_MS = 10000;

// Kept in RTC memory (no constructor runs on it): it survives a crash and is lost with the
// power, which is what a count of crashes in a row needs, without wearing the flash.
struct CrashRecord {
  uint32_t magic;
  uint32_t crashes;
  uint32_t check;
};
constexpr uint32_t RECORD_MAGIC = 0x52534355;  // "RSCU"

constexpr void store(CrashRecord& record, const uint32_t crashes) {
  record.magic = RECORD_MAGIC;
  record.crashes = crashes;
  record.check = ~(RECORD_MAGIC ^ crashes);
}

// Counts this boot in and returns the crashes in a row that led to it. `afterCrash` is a
// panic or watchdog reset; every other start ends the series.
constexpr uint32_t noteBoot(CrashRecord& record, const bool afterCrash) {
  const bool valid = record.magic == RECORD_MAGIC && record.check == ~(RECORD_MAGIC ^ record.crashes) &&
                     record.crashes <= CRASHES_BEFORE_RESCUE;
  uint32_t crashes = 0;
  if (afterCrash) crashes = valid ? record.crashes + 1 : 1;
  if (crashes > CRASHES_BEFORE_RESCUE) crashes = CRASHES_BEFORE_RESCUE;
  store(record, crashes);
  return crashes;
}

constexpr bool crashedTooOften(const uint32_t crashes) { return crashes >= CRASHES_BEFORE_RESCUE; }

// A deep-sleep wake is already known to be a Power press. Any other start (Reset, power
// restored, crash, the Metalio's power key) must show Power itself: on the A4, Up and Down
// together are a hardware reset and leave Up down on their own.
constexpr bool keysAskForRescue(const bool restartedItself, const bool wokenByPower, const bool powerHeld,
                                const bool upHeld) {
  return !restartedItself && upHeld && (wokenByPower || powerHeld);
}

}  // namespace BootRescue
