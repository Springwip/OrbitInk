#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// A book's earlier reads ("Read again" / "Reset reading" on a finished book), as BookOrbit keeps
// them: each read through is its own attempt with its dates, and the book's statistics then
// describe the current read. BookReadingStats keeps the current read; this record keeps what the
// earlier ones were, newest last. Free of storage code so it can be tested on its own
// (test/reading_reset); ReadHistoryFile does the file work.
namespace ReadHistory {

struct Date {
  uint16_t year = 0;
  uint8_t month = 0;
  uint8_t day = 0;

  bool operator==(const Date&) const = default;
};

struct PastRead {
  Date started;
  Date finished;
  uint32_t readingSeconds = 0;
  uint16_t sessions = 0;
  uint32_t pagesTurned = 0;

  bool operator==(const PastRead&) const = default;
};

// On-disk form (docs/file-formats.md): magic, version, the number of finished reads ever
// archived (it keeps counting once the oldest entries are dropped), the entry count, then the
// entries, in the device's byte order.
constexpr uint32_t MAGIC = 0x48524F42;  // "BORH"
constexpr uint8_t VERSION = 1;
constexpr size_t MAX_READS = 8;
constexpr size_t HEADER_SIZE = 4 + 1 + 2 + 1;
constexpr size_t ENTRY_SIZE = 4 + 4 + 4 + 2 + 4;
constexpr size_t MAX_SIZE = HEADER_SIZE + MAX_READS * ENTRY_SIZE;

struct History {
  uint16_t finishedReads = 0;  // all reads archived, also those no longer listed
  uint8_t count = 0;
  PastRead reads[MAX_READS];

  // Which read the current one is: 1 for a first read.
  constexpr int currentReadNumber() const { return finishedReads + 1; }

  // Adds a finished read; past MAX_READS the oldest listed one goes.
  // The same read twice is a retry: archived, then the statistics could not be reset.
  void append(const PastRead& read) {
    if (count > 0 && read.readingSeconds > 0 && reads[count - 1] == read) return;
    if (count == MAX_READS) {
      memmove(&reads[0], &reads[1], sizeof(PastRead) * (MAX_READS - 1));
      count--;
    }
    reads[count++] = read;
    if (finishedReads < UINT16_MAX) finishedReads++;
  }
};

namespace detail {
inline void putDate(uint8_t*& out, const Date& date) {
  memcpy(out, &date.year, 2);
  out[2] = date.month;
  out[3] = date.day;
  out += 4;
}
inline Date getDate(const uint8_t*& in) {
  Date date;
  memcpy(&date.year, in, 2);
  date.month = in[2];
  date.day = in[3];
  in += 4;
  return date;
}
}  // namespace detail

// Returns the number of bytes written to out (MAX_SIZE is always enough).
inline size_t encode(const History& history, uint8_t out[MAX_SIZE]) {
  uint8_t* p = out;
  memcpy(p, &MAGIC, 4);
  p += 4;
  *p++ = VERSION;
  memcpy(p, &history.finishedReads, 2);
  p += 2;
  const uint8_t count = history.count > MAX_READS ? MAX_READS : history.count;
  *p++ = count;
  // cppcheck-suppress knownConditionTrueFalse
  for (uint8_t i = 0; i < count; ++i) {
    const PastRead& read = history.reads[i];
    detail::putDate(p, read.started);
    detail::putDate(p, read.finished);
    memcpy(p, &read.readingSeconds, 4);
    memcpy(p + 4, &read.sessions, 2);
    memcpy(p + 6, &read.pagesTurned, 4);
    p += 10;
  }
  return static_cast<size_t>(p - out);
}

// Anything that is not a whole record of this version is no history: the book then counts as
// being read for the first time, which is never worse than a wrong count.
inline bool decode(const uint8_t* data, const size_t size, History& out) {
  out = History{};
  if (data == nullptr || size < HEADER_SIZE) return false;
  uint32_t magic = 0;
  memcpy(&magic, data, 4);
  if (magic != MAGIC || data[4] != VERSION) return false;
  History history;
  memcpy(&history.finishedReads, data + 5, 2);
  const uint8_t count = data[7];
  if (count > MAX_READS || size < HEADER_SIZE + count * ENTRY_SIZE || history.finishedReads < count) return false;
  const uint8_t* p = data + HEADER_SIZE;
  for (uint8_t i = 0; i < count; ++i) {
    PastRead& read = history.reads[i];
    read.started = detail::getDate(p);
    read.finished = detail::getDate(p);
    memcpy(&read.readingSeconds, p, 4);
    memcpy(&read.sessions, p + 4, 2);
    memcpy(&read.pagesTurned, p + 6, 4);
    p += 10;
  }
  history.count = count;
  out = history;
  return true;
}

}  // namespace ReadHistory
