#pragma once
#include <HalStorage.h>

#include <array>
#include <cstdint>
#include <string>

#include "ReadingStatsUtils.h"
#include "StatsCounterId.h"

// Per-book reading statistics, persisted to cachePath/stats_v7_<reader>.bin.
struct BookReadingStats {
  uint16_t sessionCount = 0;              // Total times this book was opened
  uint32_t totalReadingSeconds = 0;       // Accumulated reading time in seconds
  uint32_t totalPagesTurned = 0;          // Total forward page turns after the dwell threshold
  bool isCompleted = false;               // Whether the user manually marked this book as finished
  uint16_t avgSecondsPerForwardPage = 0;  // Running average pace for time-left estimates
  uint16_t paceFractionMillis = 0;        // Millisecond remainder beyond avgSecondsPerForwardPage (0..999)
  uint16_t paceSampleCount = 0;           // Number of forward-page pace samples included in the average
  uint32_t estimatedTimeLeftSeconds = 0;  // Last live reader book time-left estimate; 0 means unavailable
  bool startDateManual = false;           // Permanent user override for the reading start date
  bool finishedDateManual = false;        // Permanent user override for the finished date
  ReadingStatsDate startDate;             // First qualifying reading date (or manual override)
  ReadingStatsDate finishedDate;          // Manual or auto-finished date on X3
  std::array<uint32_t, READING_TIME_BUCKET_COUNT> timeOfDaySeconds{};
  std::array<uint32_t, READING_DAY_OF_WEEK_COUNT> dayOfWeekSeconds{};
  StatsCounterId counterId;
  // Not stored: a stats file is on the card and the card did not give it. The counts then start
  // from zero in memory, and save() refuses to put them over those of the card.
  bool unreadable = false;

  // Loads stats from cachePath/stats_v7_<reader>.bin, with fallback reads from the
  // supported older versioned filenames and legacy cachePath/stats.bin. Returns
  // default-constructed stats if no compatible file exists, marked `unreadable` if one does and
  // still cannot be read after a few tries.
  static BookReadingStats load(const std::string& cachePath);

  // Read-only completion check for list views: reads the first usable
  // snapshot in load() order, including interrupted-save files, without
  // logging failed opens or renaming/migrating anything.
  static bool peekCompleted(const std::string& cachePath);

  // The same answer from the book's cache folder, already open at its start, for a pass over
  // every book: its files are read as the folder lists them, with no search by path. slotName
  // is the current format's file name on this reader. Unknown when only another format or reader
  // left stats there, or the folder could not be read through: peekCompleted() then tells.
  enum class Finished : uint8_t { No, Yes, Unknown };
  static Finished peekCompletedIn(HalFile& cacheFolder, const std::string& slotName);
  // A current stats file of this cache folder, before it is resolved to this reader's.
  static std::string currentFile(const std::string& cachePath);

  // Checked export: false for missing, malformed, or unsupported snapshots.
  static bool loadForUpload(const std::string& cachePath, BookReadingStats& stats);

  // Alternates checksum-checked device-qualified stats_v7 files and .bak snapshots in place.
  // Returns false if the new snapshot could not be saved.
  bool save(const std::string& cachePath) const;

  // For stats loaded `unreadable`: adds what was counted since to the stats of the card, if it
  // answers again. Once, when the reader leaves the book.
  bool addToSaved(const std::string& cachePath) const;

  // Deletes all supported versioned snapshots and transaction files,
  // and legacy cachePath/stats.bin. Missing files are
  // treated as success.
  static bool remove(const std::string& cachePath);

  // Starts the book again as a new read ("Read again", "Reset reading" on a finished book),
  // as BookOrbit opens a new reading attempt: what describes one read (sessions, time, pages,
  // dates, the finished mark, the time-of-day buckets) starts from zero under a new counter id,
  // so a stats server sees a new counter set rather than counters going down. The reading pace
  // is the reader's, not the read's: it stays. The caller archives the finished read first.
  void startNewRead();

  uint32_t averageForwardPageMillis() const;
  void setAverageForwardPageMillis(uint32_t millis);

  // Updates the running reading pace with one forward page dwell sample.
  void recordForwardPageRead(uint32_t seconds);

  // Attributes reading time to local date/time buckets when RTC data exists.
  void recordReadingSpan(const ReadingStatsDateTime& localStart, uint32_t seconds);

  // Estimates the time left from how long the book has taken so far. False when too
  // little has been read to tell.
  bool fallbackTimeLeft(float progressPercent, uint32_t& seconds) const;

  // The reader's own estimate when it has saved one, otherwise the fallback above.
  bool estimatedTimeLeft(float progressPercent, uint32_t& seconds) const;

  // Formats a duration in seconds into a human-readable string.
  // Output examples: "< 1 min", "45 min", "2h 30 min"
  static void formatDuration(uint32_t seconds, char* buf, size_t len);

 private:
  static bool read(const std::string& cachePath, BookReadingStats& stats, bool& readError);
};
