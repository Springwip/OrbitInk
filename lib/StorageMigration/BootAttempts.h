#pragma once

#include <cstdint>

// BOOT-1 (L2 meta-rapport-7): the migration runs before the crash report and the rescue
// mode, so a migration that crashes the reader on some unforeseen card would restart it
// for ever. The boot counts the migrations it starts and clears the count when one
// returns, whatever its outcome; a count of kMaxUnfinished on entry means that many boots
// in a row died inside the migration, so this boot shows the data-folder error instead of
// a third try. The count lives where a crash or a software restart keeps it (RTC memory
// on the device); a cold start loses it, which only allows two more tries.
namespace storage_migration {

struct BootAttempts {
  static constexpr uint32_t kMagic = 0x4D494731;  // "MIG1": anything else is uninitialised memory
  static constexpr uint32_t kMaxUnfinished = 2;
  uint32_t magic;
  uint32_t unfinished;

  // True when this boot may run the migration (counted as started). False = the error
  // screen; the count is cleared so that the next boot, which the reader asks for from
  // that screen, tries again rather than staying on the error.
  bool begin() {
    if (magic != kMagic) {
      magic = kMagic;
      unfinished = 0;
    }
    if (unfinished >= kMaxUnfinished) {
      unfinished = 0;
      return false;
    }
    ++unfinished;
    return true;
  }

  // The migration returned (done, nothing to do or failed cleanly).
  void finished() {
    magic = kMagic;
    unfinished = 0;
  }
};

}  // namespace storage_migration
