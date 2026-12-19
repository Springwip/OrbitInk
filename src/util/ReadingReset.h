#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// "Reset reading" (book sheet, More): the person starts a book again from the beginning.
// The local position goes at once; the sync server still holds the old one until this
// device next syncs the book. Until then a small record in the book's state folder says
// when the reset happened, and the next BookOrbit sync of the book follows the rule below
// instead of offering the old position back. Free of storage and network code so the rule
// and the record can be tested on their own (test/reading_reset); ReadingResetFile does
// the file work and BookOrbitSyncActivity the server work.
namespace ReadingReset {

// On-disk form (docs/file-formats.md): magic, then the reset time in epoch seconds, in
// the device's byte order. A time of 0 means the clock was not trustworthy at the reset.
constexpr uint32_t MAGIC = 0x52524F42;  // "BORR"
constexpr size_t RECORD_SIZE = sizeof(uint32_t) + sizeof(int64_t);

struct Pending {
  bool present = false;
  int64_t resetTime = 0;  // 0 = unknown (clock not set when the reset was made)
};

inline void encode(const int64_t resetTime, uint8_t out[RECORD_SIZE]) {
  const uint32_t magic = MAGIC;
  const int64_t time = resetTime > 0 ? resetTime : 0;
  memcpy(out, &magic, sizeof(magic));
  memcpy(out + sizeof(magic), &time, sizeof(time));
}

// Anything that is not a whole record is no pending reset: a torn write never makes the
// next sync throw the server position away.
inline Pending decode(const uint8_t* data, const size_t size) {
  Pending pending;
  if (data == nullptr || size < RECORD_SIZE) return pending;
  uint32_t magic = 0;
  memcpy(&magic, data, sizeof(magic));
  if (magic != MAGIC) return pending;
  int64_t time = 0;
  memcpy(&time, data + sizeof(magic), sizeof(time));
  pending.present = true;
  pending.resetTime = time > 0 ? time : 0;
  return pending;
}

enum class Decision : uint8_t {
  NoReset,       // no reset pending: the usual sync rules apply
  UploadLocal,   // the server position predates the reset: this device's position goes up
  FollowServer,  // somebody read elsewhere after the reset: the usual rules decide
};

// remoteTimestamp is the server's date for its position, remoteAtStart whether that position
// is the start of the book (first chapter, first pages). A position the server dates after a
// known reset time, and that is not the start, was read on another reader after the reset:
// it is not the one the person threw away, so the usual rules (and the person) decide. Any
// other server position is the old one, or the start anyway: this device's position goes up.
// With no known reset time (clock not set) the reset, an explicit request, wins.
constexpr Decision decide(const Pending& pending, const int64_t remoteTimestamp, const bool remoteAtStart) {
  if (!pending.present) return Decision::NoReset;
  if (pending.resetTime > 0 && remoteTimestamp > pending.resetTime && !remoteAtStart) return Decision::FollowServer;
  return Decision::UploadLocal;
}

// The start of the book as the sync maps it into local pages: first chapter, and no more than
// one page in (mapping is exact to about a page, as in BookOrbitSmartSync::PAGE_TOLERANCE).
constexpr bool atStart(const int spineIndex, const int pageNumber) { return spineIndex == 0 && pageNumber <= 1; }

}  // namespace ReadingReset
