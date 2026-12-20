#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

// Developer metrics for Settings > System > Diagnostics and the exported report.
//
// Fixed-size and allocation-free: a few hundred bytes of .bss, no history. Counters are
// relaxed atomics (one instruction on the ESP32-S3), safe to bump from any task, and from
// the heap's failed-allocation callback, which must neither log nor allocate. Values are
// aggregates since the last cold boot or reset(); nothing is written to the card here.
//
// Two kinds of measure:
// - counters of events the firmware already detects (an allocation refused, a fallback
//   taken, a file opened, a prefetched page thrown away). Counting costs one atomic add
//   when the event happens, so they always count: a problem that happened before someone
//   turned the measures on would otherwise be lost.
// - durations, which need a timer read on every measured operation. They are recorded
//   only while timedEnabled() (Diagnostics > Performance measures, off by default).
//
// Durations are kept in histograms with fixed power-of-two millisecond classes, so a
// median or 95th percentile is an ESTIMATE, reported as the class it falls in
// ("between 128 and 255 ms"), never as an exact value.
namespace metrics {

enum class Counter : uint8_t {
  AllocFailures,       // heap refused an allocation (any capability)
  MemoryFallbacks,     // code chose its smaller or slower path because memory was short
  SilentRestarts,      // restarts through the silent-restart token since the last cold boot
  FilesOpened,         // file and folder handles opened on the card
  LookaheadUsed,       // a prefetched next page was shown
  LookaheadDiscarded,  // a prefetched next page was thrown away unused
  Count
};

const char* counterName(Counter counter);

void add(Counter counter, uint32_t amount = 1);
uint32_t value(Counter counter);

// Largest allocation the heap refused, in bytes, and the capabilities it was asked with.
void noteAllocFailure(size_t bytes, uint32_t caps);
uint32_t largestAllocFailure();
uint32_t largestAllocFailureCaps();

// Card handles open right now, and the most open at once since the last reset.
void fileOpened();
void fileClosed();
uint32_t filesOpen();
uint32_t filesOpenPeak();

// Fixed log2 classes: class 0 holds 0 ms, class k (1..15) holds [2^(k-1), 2^k - 1] ms,
// and the last class everything from 2^14 ms (16.4 s) up.
class Histogram {
 public:
  static constexpr size_t CLASSES = 16;

  void record(uint32_t ms);
  void reset();

  uint32_t count() const { return count_.load(std::memory_order_relaxed); }
  uint32_t minimum() const;  // 0 when empty
  uint32_t maximum() const { return max_.load(std::memory_order_relaxed); }
  // Total of the recorded ms (wraps after 49 days of measured time).
  uint32_t sum() const { return sum_.load(std::memory_order_relaxed); }
  uint32_t classCount(size_t index) const;

  // The class holding the given percentile (0-100): its bounds in ms. False when empty.
  // `high` is UINT32_MAX for the open last class.
  bool percentileClass(uint8_t percentile, uint32_t& low, uint32_t& high) const;

  static size_t classOf(uint32_t ms);
  static uint32_t classLow(size_t index);
  static uint32_t classHigh(size_t index);

 private:
  std::atomic<uint32_t> classes_[CLASSES]{};
  std::atomic<uint32_t> count_{0};
  std::atomic<uint32_t> min_{UINT32_MAX};
  std::atomic<uint32_t> max_{0};
  std::atomic<uint32_t> sum_{0};
};

// Whether durations are recorded (off by default; the Diagnostics setting turns it on).
bool timedEnabled();
void setTimedEnabled(bool enabled);

// Clears every counter and histogram (not the silent-restart count, which belongs to the
// boot and is restored by the caller from the RTC memory that carries it).
void reset();

}  // namespace metrics
