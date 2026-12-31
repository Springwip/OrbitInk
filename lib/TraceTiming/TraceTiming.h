#pragma once

#include <atomic>
#include <cstdint>

// Phase timings for the Diagnostics detailed trace (src/diagnostics/Trace.h).
//
// Off by default. While off, a Span costs one relaxed atomic load and nothing else, so the
// hot paths that carry one (every SD access, every panel refresh) are unchanged. While on,
// each phase accumulates the wall time during which at least one span of that phase was
// open: nested or overlapping spans of the same phase (an SD read inside an SD lock, a
// download that calls another) count once. Phases may overlap each other: an SD read
// during a cover conversion counts in both. Any task may open a span.
//
// Dependency-free on purpose (lib/hal uses it): it knows no file, log or setting.
namespace trace {

enum class Phase : uint8_t {
  Enter,    // an activity's onEnter()
  Render,   // an activity's render(), panel refresh included
  Refresh,  // the e-ink panel refresh itself
  Sd,       // SD card access (HalStorage lock held)
  Cover,    // cover and thumbnail conversion
  Network,  // HTTP requests and downloads
  Book,     // an EPUB's index and styles, read or built (Epub::load)
  Unzip,    // a chapter unpacked from the EPUB to the SD card
  Layout,   // a chapter parsed and cut into pages
  Font,     // an outline font opened, a glyph measured or drawn (not one found in the caches)
  Count
};

inline constexpr size_t PHASE_COUNT = static_cast<size_t>(Phase::Count);

namespace detail {
extern std::atomic<bool> enabled;
}

inline bool enabled() { return detail::enabled.load(std::memory_order_relaxed); }
// Turning on clears the totals.
void setEnabled(bool on);

void begin(Phase phase);
void end(Phase phase);

// Milliseconds accumulated per phase since the last call (or since enabling), then zeroed.
// A phase still open counts up to now and keeps running.
void takeTotals(uint32_t outMs[PHASE_COUNT]);

class Span {
 public:
  explicit Span(const Phase phase) : phase_(phase), on_(enabled()) {
    if (on_) begin(phase_);
  }
  ~Span() {
    if (on_) end(phase_);
  }
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;

 private:
  Phase phase_;
  bool on_;
};

}  // namespace trace
