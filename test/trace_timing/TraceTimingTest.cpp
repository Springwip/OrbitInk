#include <TraceTiming.h>
#include <gtest/gtest.h>

#include <chrono>
#include <thread>

namespace {

uint32_t phaseMs(const uint32_t (&ms)[trace::PHASE_COUNT], const trace::Phase phase) {
  return ms[static_cast<size_t>(phase)];
}

void sleepMs(const int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// The spans cost nothing and record nothing while the trace is off.
TEST(TraceTiming, OffRecordsNothing) {
  trace::setEnabled(false);
  {
    trace::Span span(trace::Phase::Sd);
    sleepMs(15);
  }
  trace::setEnabled(true);  // clears the totals; nothing may have been kept from before
  uint32_t ms[trace::PHASE_COUNT];
  trace::takeTotals(ms);
  for (const uint32_t value : ms) EXPECT_EQ(value, 0u);
  trace::setEnabled(false);
}

// A span nested in a span of the same phase (a storage call inside another) counts once.
TEST(TraceTiming, NestedSpansOfOnePhaseCountOnce) {
  trace::setEnabled(true);
  {
    trace::Span outer(trace::Phase::Sd);
    sleepMs(20);
    {
      trace::Span inner(trace::Phase::Sd);
      sleepMs(20);
    }
  }
  uint32_t ms[trace::PHASE_COUNT];
  trace::takeTotals(ms);
  EXPECT_GE(phaseMs(ms, trace::Phase::Sd), 38u);
  EXPECT_LT(phaseMs(ms, trace::Phase::Sd), 75u);
  EXPECT_EQ(phaseMs(ms, trace::Phase::Network), 0u);
  trace::setEnabled(false);
}

// takeTotals() hands over what was measured and starts again from zero; a span still open
// is counted up to now and keeps running for the next total.
TEST(TraceTiming, TakeTotalsSplitsAnOpenSpan) {
  trace::setEnabled(true);
  uint32_t ms[trace::PHASE_COUNT];
  {
    trace::Span span(trace::Phase::Network);
    sleepMs(20);
    trace::takeTotals(ms);
    EXPECT_GE(phaseMs(ms, trace::Phase::Network), 18u);
    sleepMs(20);
  }
  trace::takeTotals(ms);
  EXPECT_GE(phaseMs(ms, trace::Phase::Network), 18u);
  EXPECT_LT(phaseMs(ms, trace::Phase::Network), 40u);
  trace::takeTotals(ms);
  EXPECT_EQ(phaseMs(ms, trace::Phase::Network), 0u);
  trace::setEnabled(false);
}

// Switched on in the middle of a span: its end must not drive the count below zero.
TEST(TraceTiming, SpanEndingAfterSwitchOnIsHarmless) {
  trace::setEnabled(false);
  {
    trace::Span before(trace::Phase::Cover);  // not recorded: trace was off
    trace::setEnabled(true);
  }
  {
    trace::Span after(trace::Phase::Cover);
    sleepMs(10);
  }
  uint32_t ms[trace::PHASE_COUNT];
  trace::takeTotals(ms);
  EXPECT_GE(phaseMs(ms, trace::Phase::Cover), 8u);
  EXPECT_LT(phaseMs(ms, trace::Phase::Cover), 60u);
  trace::setEnabled(false);
}

}  // namespace
