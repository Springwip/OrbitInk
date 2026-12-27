#pragma once

#include <Logging.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace MemoryBudget {

// The guards that make the firmware skip or postpone something without telling the reader.
// The others already log an error with the figures they saw.
enum class Guard : uint8_t {
  BackgroundLayout,   // laying out the rest of the chapter while the reader is idle
  NextChapter,        // indexing the next chapter, rebuilding a sleep page
  PagePreparation,    // preparing the fonts of the next page
  PreviousPage,       // keeping the previous page in memory
  PositionMint,       // computing a BookOrbit position for a bookmark or a highlight
  ConnectionSharing,  // keeping one HTTPS connection for several requests
  Count
};

// Hands `allowed` back. A guard is asked many times a second while memory stays short: only
// the first refusal after an acceptance is logged. Read by scripts/reader_metrics.py: keep
// the format.
inline bool noteGuard(const Guard guard, const bool allowed, [[maybe_unused]] const uint32_t freeHeap,
                      [[maybe_unused]] const uint32_t largestBlock) {
  [[maybe_unused]] static constexpr const char* NAMES[] = {"background-layout", "next-chapter",  "page-preparation",
                                                           "previous-page",     "position-mint", "connection-sharing"};
  static_assert(sizeof(NAMES) / sizeof(NAMES[0]) == static_cast<size_t>(Guard::Count));
  static std::atomic<uint32_t> refusing{0};
  const auto index = static_cast<uint32_t>(guard);
  const uint32_t bit = 1U << index;
  if (allowed) {
    if (refusing.load(std::memory_order_relaxed) & bit) refusing.fetch_and(~bit, std::memory_order_relaxed);
    return true;
  }
  if ((refusing.fetch_or(bit, std::memory_order_relaxed) & bit) == 0) {
    LOG_INF("MEM", "Memory guard %s: refused, internal %lu/%lu", NAMES[index], static_cast<unsigned long>(freeHeap),
            static_cast<unsigned long>(largestBlock));
  }
  return false;
}

}  // namespace MemoryBudget
