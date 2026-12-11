#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace diag {

// Byte FIFO of whole log lines over caller-owned storage. Not thread-safe: the journal
// holds its mutex around every call. A line that does not fit is dropped and counted,
// so a burst never blocks the task that logs; the oldest lines are never overwritten
// because they are the next to reach the card.
class LineRing {
 public:
  void attach(uint8_t* storage, size_t capacity) {
    storage_ = storage;
    capacity_ = storage ? capacity : 0;
    head_ = tail_ = used_ = 0;
    dropped_ = 0;
  }
  size_t capacity() const { return capacity_; }
  size_t used() const { return used_; }
  uint32_t dropped() const { return dropped_; }
  void resetDropped() { dropped_ = 0; }

  // Appends a line; `terminate` adds the newline a truncated line lacks, in the same entry.
  bool push(const char* line, size_t length, bool terminate = false) {
    const size_t total = length + (terminate ? 1 : 0);
    if (total == 0) return true;
    if (!storage_ || total > capacity_ - used_) {
      ++dropped_;
      return false;
    }
    write(line, length);
    if (terminate) write("\n", 1);
    return true;
  }

  // Copies up to `capacity` bytes ending on a line boundary into `out` and removes them.
  // A line longer than `capacity` (never produced by the logger) is passed in pieces.
  size_t popLines(char* out, size_t capacity) {
    size_t take = used_ < capacity ? used_ : capacity;
    if (take == 0) return 0;
    copyOut(out, take);
    if (take < used_) {
      size_t lastNewline = take;
      while (lastNewline > 0 && out[lastNewline - 1] != '\n') --lastNewline;
      if (lastNewline > 0) take = lastNewline;
    }
    tail_ = (tail_ + take) % capacity_;
    used_ -= take;
    return take;
  }

 private:
  void write(const char* data, size_t length) {
    const size_t first = length < capacity_ - head_ ? length : capacity_ - head_;
    memcpy(storage_ + head_, data, first);
    if (first < length) memcpy(storage_, data + first, length - first);
    head_ = (head_ + length) % capacity_;
    used_ += length;
  }
  void copyOut(char* out, size_t length) const {
    const size_t first = length < capacity_ - tail_ ? length : capacity_ - tail_;
    memcpy(out, storage_ + tail_, first);
    if (first < length) memcpy(out + first, storage_, length - first);
  }

  uint8_t* storage_ = nullptr;
  size_t capacity_ = 0;
  size_t head_ = 0;
  size_t tail_ = 0;
  size_t used_ = 0;
  uint32_t dropped_ = 0;
};

}  // namespace diag
