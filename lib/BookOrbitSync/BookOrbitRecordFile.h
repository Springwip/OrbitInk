#pragma once
#include <HalStorage.h>

#include <cstdint>
#include <string>

/**
 * How BookOrbit sync's position stores (BookOrbitAnnotationStore, BookOrbitBookmarkStore) reach
 * the card.
 *
 * A record lost from these stores is not recovered by re-stamping it: the new record carries a
 * new datetime, and the server, which keys on datetime and position, then holds the highlight or
 * bookmark twice. So a save writes a temporary file, syncs and closes it, then replaces the
 * store through a backup that the next read restores (lib/Serialization/AtomicFile.h); and a
 * store that is present but cannot be read is reported as such, never as missing or shorter.
 */
namespace bookorbit_record_file {
enum class Read : uint8_t {
  Ok,       // read whole, or up to where the file really ends
  Absent,   // no store yet
  Damaged,  // not a store of this kind (wrong magic): the next save starts it over, as before
  Failed,   // present, but the card did not give it back: leave it untouched
};

// Restores what an interrupted save left, then opens the store. Absent or Failed otherwise.
Read openForRead(const char* tag, const std::string& path, FsFile& file);

// After a read came back short: the card failed with bytes still ahead (true), or the file
// really ends there (false: a save cut before atomic saves, whose whole records still count).
inline bool shortReadWasError(const FsFile& file) { return file.available() > 0; }

// Opens the temporary file a save writes.
bool beginWrite(const char* tag, const std::string& path, FsFile& file);
// Syncs, closes and publishes what beginWrite opened. written=false: the save failed part
// way, the temporary file is dropped and the store stays as it was.
bool finishWrite(const char* tag, const std::string& path, FsFile& file, bool written);
}  // namespace bookorbit_record_file
