#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

// What the firmware asks the SD card to write, by family of files, since the last start.
// Counted by the device HAL at the file layer: bytes and calls the application asked for,
// not the commands SdFat sends to the card (folder entries and the FAT come on top).
// Fixed size, no allocation, relaxed atomics: safe from any task.
namespace metrics::card {

enum class Family : uint8_t {
  Settings,  // settings, credentials, device state
  Reading,   // positions, statistics, bookmarks, clippings, events waiting for a sync
  Cache,     // rebuilt when missing: chapters, covers, indexes, sleep frames
  Transfer,  // books and everything else a download or an upload brings
  Journal,   // diagnostics and the sync journal
  Other,
  Count
};

const char* name(Family family);
Family familyOf(const char* path);

struct Totals {
  uint32_t files = 0;  // openings that wrote at least once
  uint32_t bytes = 0;
  uint32_t calls = 0;
  uint32_t syncs = 0;
};

void fileWritten(Family family);
void written(Family family, size_t bytes);
void synced(Family family, uint32_t times = 1);
Totals totals(Family family);
void reset();

// "settings=files/bytes/calls/syncs reading=... ", only the families that wrote.
// False, and an empty string, when nothing was written (always so on the simulator).
bool describe(char* out, size_t capacity);

}  // namespace metrics::card
