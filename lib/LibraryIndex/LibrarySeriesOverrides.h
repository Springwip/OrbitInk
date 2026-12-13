#pragma once
// Series a book's source gave it, which the Library uses before the EPUB's own.
//
// A book downloaded from BookOrbit belongs to the series the server records for it, but the
// file the server sends carries only what its EPUB says, often nothing. The download stores
// the server's series and volume here, by the book's path; the Library build then takes them
// over the EPUB's (server metadata first, EPUB as the fallback, never the file or folder name).
//
// /.crosspoint/library_series.bin: magic "LSO1", u16 count, then per book u16 path length,
// the path, u8 series length, the series, u8 volume length, the volume as the server wrote it
// ("2.5"). Every change rewrites the file through a temporary one, so a power cut leaves the
// old or the new list. A book in no series is not listed: its EPUB decides. A book whose
// series was taken away keeps an entry with an empty series until the next Library build
// has read its EPUB again (the index still holds the old series), then the entry goes.
//
// A build keeps only {path hash, record offset} per book in RAM (12 bytes, at most
// MAX_ENTRIES), and reads a record back only for a path whose hash matches.
#include <HalStorage.h>

#include <cstdint>
#include <memory>
#include <string>

namespace library {

inline constexpr uint16_t SERIES_OVERRIDES_MAX_ENTRIES = 2048;

// Records the series and volume the source gave the book at `path`; an empty series removes
// the book's entry. Past the cap, the oldest entries go. False when the file could not be
// written (the Library then shows the EPUB's series, as before).
bool setSeriesOverride(const std::string& path, const std::string& series, const std::string& volume);
// Follows a book renamed or moved on the device. No-op when the book has no entry.
void relocateSeriesOverride(const std::string& oldPath, const std::string& newPath);
// Takes the source's series away from the book at `path`: its EPUB decides again.
void removeSeriesOverride(const std::string& path);
// After a Library build that read those books again: forgets the taken-away entries.
void dropClearedSeriesOverrides();

// Read-only view used by one Library build.
class SeriesOverrides {
 public:
  // False when there is no file or it cannot be read: find() then finds nothing.
  bool load();
  // The series and volume recorded for `path`, if any. An empty series: the source took
  // the book's series away since the last build, so its EPUB must be read again.
  bool find(const std::string& path, std::string& series, std::string& volume);
  bool hasCleared() const { return hasCleared_; }
  void close();

 private:
  struct Slot {
    uint64_t hash;
    uint32_t offset;
  };
  HalFile file_;
  std::unique_ptr<Slot[]> slots_;
  uint16_t count_ = 0;
  bool hasCleared_ = false;
};

}  // namespace library
