#pragma once
// Series a book's source gave it, which the Library uses before the EPUB's own.
//
// A book downloaded from BookOrbit belongs to the series the server records for it, but the
// file the server sends carries only what its EPUB says, often nothing. The download stores
// the server's series and volume here, by the book's path; the Library build then takes them
// over the EPUB's (server metadata first, EPUB as the fallback, never the file or folder name).
//
// /.orbitink/library_series.bin: magic "LSO3", u16 count, then per book u16 path length,
// the path, u32 file size, u32 modification time, u8 series length, the series, u8 volume length, the volume as the
// server wrote it ("2.5"). Every change rewrites the file through a temporary one and
// keeps the old list as .bak until the new one is in place, so a power cut leaves one of them;
// a list the card cannot read is never replaced. A book in no series is not listed: its EPUB decides. A
// book whose series was taken away keeps an entry with an empty series until the next Library
// build has read its EPUB again (the index still holds the old series), then the entry goes.
//
// An entry is recorded once the book is on the card and holds its size and modification
// time: it applies only to that file at that path. A book deleted on the device, from the web portal, over
// WebDAV or USB, and another one put at the same path later, does not inherit the series; the
// next Library build forgets such an entry.
//
// A build keeps only {path hash, record offset} per book in RAM (12 bytes, at most
// MAX_ENTRIES), and reads a record back only for a path whose hash matches.
#include <HalStorage.h>

#include <cstdint>
#include <memory>
#include <string>

namespace library {

inline constexpr uint16_t SERIES_OVERRIDES_MAX_ENTRIES = 2048;

// The series and volume the source gave the book now at `path`.
struct SeriesOverride {
  std::string path;
  std::string series;
  std::string volume;
};

// Records the series and volume the source gave the book at `path`, bound to the size and
// modification time of the file there now; an empty series takes an earlier one away. Writes nothing when nothing
// changes (a book in no series that had none). Past the cap, the oldest entries go. False when
// the book is not on the card or the file could not be written (the Library then shows the
// EPUB's series, as before).
bool setSeriesOverride(const std::string& path, const std::string& series, const std::string& volume);
// The same for several books in one rewrite of the list (a batch download).
bool setSeriesOverrides(const SeriesOverride* overrides, size_t count);
// Follows a book renamed or moved on the device. No-op when the book has no entry.
void relocateSeriesOverride(const std::string& oldPath, const std::string& newPath);
// After a Library build: forgets the entries `stale` names (path hashes whose file is no
// longer the recorded one) and, with `dropCleared`, the taken-away entries that build read
// again and installed.
void pruneSeriesOverrides(bool dropCleared, const uint64_t* stale, size_t staleCount);

// Read-only view used by one Library build.
class SeriesOverrides {
 public:
  // False when there is no file or it cannot be read: find() then finds nothing.
  bool load();
  // The series and volume recorded for the file at `path` (same size and modification time), if any. An
  // empty series: the source took the book's series away since the last build, so its EPUB
  // must be read again. An entry for another file at that path is remembered as stale.
  bool find(const std::string& path, uint32_t fileSize, uint32_t modified, std::string& series, std::string& volume);
  bool hasCleared() const { return hasCleared_; }
  // Path hashes of the entries find() met for another file, for pruneSeriesOverrides().
  static constexpr size_t MAX_STALE = 16;  // more wait for the next build
  const uint64_t* stale() const { return stale_; }
  size_t staleCount() const { return staleCount_; }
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
  uint64_t stale_[MAX_STALE] = {};
  size_t staleCount_ = 0;
};

}  // namespace library
