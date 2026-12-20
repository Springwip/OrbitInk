#include "DiagnosticsMetrics.h"

namespace metrics {
namespace {
constexpr size_t COUNTERS = static_cast<size_t>(Counter::Count);
std::atomic<uint32_t> counters[COUNTERS]{};
std::atomic<uint32_t> allocFailLargest{0};
std::atomic<uint32_t> allocFailCaps{0};
std::atomic<uint32_t> openFiles{0};
std::atomic<uint32_t> openFilesPeak{0};
std::atomic<bool> timed{false};

constexpr const char* COUNTER_NAMES[COUNTERS] = {
    "alloc_failures", "memory_fallbacks", "silent_restarts", "files_opened", "lookahead_used", "lookahead_discarded",
};

// Raises `slot` to `candidate` if it is larger; lock-free, any task.
void raiseTo(std::atomic<uint32_t>& slot, const uint32_t candidate) {
  uint32_t seen = slot.load(std::memory_order_relaxed);
  while (candidate > seen && !slot.compare_exchange_weak(seen, candidate, std::memory_order_relaxed)) {
  }
}

void lowerTo(std::atomic<uint32_t>& slot, const uint32_t candidate) {
  uint32_t seen = slot.load(std::memory_order_relaxed);
  while (candidate < seen && !slot.compare_exchange_weak(seen, candidate, std::memory_order_relaxed)) {
  }
}
}  // namespace

const char* counterName(const Counter counter) {
  const auto index = static_cast<size_t>(counter);
  return index < COUNTERS ? COUNTER_NAMES[index] : "?";
}

void add(const Counter counter, const uint32_t amount) {
  const auto index = static_cast<size_t>(counter);
  if (index < COUNTERS) counters[index].fetch_add(amount, std::memory_order_relaxed);
}

uint32_t value(const Counter counter) {
  const auto index = static_cast<size_t>(counter);
  return index < COUNTERS ? counters[index].load(std::memory_order_relaxed) : 0;
}

void noteAllocFailure(const size_t bytes, const uint32_t caps) {
  add(Counter::AllocFailures);
  const uint32_t size = bytes > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(bytes);
  if (size > allocFailLargest.load(std::memory_order_relaxed)) {
    allocFailCaps.store(caps, std::memory_order_relaxed);
    raiseTo(allocFailLargest, size);
  }
}

uint32_t largestAllocFailure() { return allocFailLargest.load(std::memory_order_relaxed); }
uint32_t largestAllocFailureCaps() { return allocFailCaps.load(std::memory_order_relaxed); }

void fileOpened() {
  add(Counter::FilesOpened);
  raiseTo(openFilesPeak, openFiles.fetch_add(1, std::memory_order_relaxed) + 1);
}

void fileClosed() {
  // Never below zero: a handle opened before a reset() may close after it.
  uint32_t seen = openFiles.load(std::memory_order_relaxed);
  while (seen > 0 && !openFiles.compare_exchange_weak(seen, seen - 1, std::memory_order_relaxed)) {
  }
}

uint32_t filesOpen() { return openFiles.load(std::memory_order_relaxed); }
uint32_t filesOpenPeak() { return openFilesPeak.load(std::memory_order_relaxed); }

size_t Histogram::classOf(const uint32_t ms) {
  if (ms == 0) return 0;
  size_t bits = 0;
  for (uint32_t v = ms; v != 0; v >>= 1) ++bits;  // 1 ms -> 1, 2-3 -> 2, 4-7 -> 3 ...
  return bits < CLASSES ? bits : CLASSES - 1;
}

uint32_t Histogram::classLow(const size_t index) { return index == 0 ? 0 : 1u << (index - 1); }

uint32_t Histogram::classHigh(const size_t index) {
  if (index == 0) return 0;
  if (index >= CLASSES - 1) return UINT32_MAX;
  return (1u << index) - 1;
}

void Histogram::record(const uint32_t ms) {
  classes_[classOf(ms)].fetch_add(1, std::memory_order_relaxed);
  count_.fetch_add(1, std::memory_order_relaxed);
  sum_.fetch_add(ms, std::memory_order_relaxed);
  lowerTo(min_, ms);
  raiseTo(max_, ms);
}

void Histogram::reset() {
  for (auto& c : classes_) c.store(0, std::memory_order_relaxed);
  count_.store(0, std::memory_order_relaxed);
  min_.store(UINT32_MAX, std::memory_order_relaxed);
  max_.store(0, std::memory_order_relaxed);
  sum_.store(0, std::memory_order_relaxed);
}

uint32_t Histogram::minimum() const {
  const uint32_t m = min_.load(std::memory_order_relaxed);
  return m == UINT32_MAX ? 0 : m;
}

uint32_t Histogram::classCount(const size_t index) const {
  return index < CLASSES ? classes_[index].load(std::memory_order_relaxed) : 0;
}

bool Histogram::percentileClass(const uint8_t percentile, uint32_t& low, uint32_t& high) const {
  uint32_t counts[CLASSES];
  uint64_t total = 0;
  for (size_t i = 0; i < CLASSES; ++i) {
    counts[i] = classes_[i].load(std::memory_order_relaxed);
    total += counts[i];
  }
  if (total == 0) return false;
  const uint8_t p = percentile > 100 ? 100 : percentile;
  // Rank of the sample at that percentile, 1-based (nearest-rank method).
  uint64_t rank = (total * p + 99) / 100;
  if (rank == 0) rank = 1;
  uint64_t seen = 0;
  for (size_t i = 0; i < CLASSES; ++i) {
    seen += counts[i];
    if (seen >= rank) {
      low = classLow(i);
      high = classHigh(i);
      return true;
    }
  }
  low = classLow(CLASSES - 1);
  high = classHigh(CLASSES - 1);
  return true;
}

bool timedEnabled() { return timed.load(std::memory_order_relaxed); }
void setTimedEnabled(const bool enabled) { timed.store(enabled, std::memory_order_relaxed); }

void reset() {
  for (size_t i = 0; i < COUNTERS; ++i) {
    if (i == static_cast<size_t>(Counter::SilentRestarts)) continue;
    counters[i].store(0, std::memory_order_relaxed);
  }
  allocFailLargest.store(0, std::memory_order_relaxed);
  allocFailCaps.store(0, std::memory_order_relaxed);
  openFilesPeak.store(openFiles.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

}  // namespace metrics
