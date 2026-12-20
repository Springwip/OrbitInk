// lib/Diagnostics/DiagnosticsMetrics: fixed-size counters and duration histograms for Diagnostics.
#include <gtest/gtest.h>

#include <thread>
#include <vector>

#include "DiagnosticsMetrics.h"

namespace {

class Metrics : public ::testing::Test {
 protected:
  void SetUp() override {
    metrics::reset();
    metrics::setTimedEnabled(false);
  }
};

TEST_F(Metrics, ClassesArePowersOfTwoMilliseconds) {
  using H = metrics::Histogram;
  EXPECT_EQ(H::classOf(0), 0u);
  EXPECT_EQ(H::classOf(1), 1u);
  EXPECT_EQ(H::classOf(2), 2u);
  EXPECT_EQ(H::classOf(3), 2u);
  EXPECT_EQ(H::classOf(4), 3u);
  EXPECT_EQ(H::classOf(255), 8u);
  EXPECT_EQ(H::classOf(256), 9u);
  EXPECT_EQ(H::classOf(16383), 14u);
  EXPECT_EQ(H::classOf(16384), 15u);
  EXPECT_EQ(H::classOf(UINT32_MAX), 15u);
  for (size_t c = 1; c < H::CLASSES; ++c) {
    EXPECT_EQ(H::classOf(H::classLow(c)), c);
    if (c + 1 < H::CLASSES) {
      EXPECT_EQ(H::classOf(H::classHigh(c)), c);
      EXPECT_EQ(H::classHigh(c) + 1, H::classLow(c + 1));
    }
  }
  EXPECT_EQ(H::classHigh(H::CLASSES - 1), UINT32_MAX);
}

TEST_F(Metrics, HistogramKeepsCountMinMaxSum) {
  metrics::Histogram h;
  uint32_t low = 0, high = 0;
  EXPECT_FALSE(h.percentileClass(50, low, high));
  EXPECT_EQ(h.minimum(), 0u);
  for (const uint32_t ms : {12u, 7u, 300u, 40u}) h.record(ms);
  EXPECT_EQ(h.count(), 4u);
  EXPECT_EQ(h.minimum(), 7u);
  EXPECT_EQ(h.maximum(), 300u);
  EXPECT_EQ(h.sum(), 359u);
  h.reset();
  EXPECT_EQ(h.count(), 0u);
  EXPECT_EQ(h.maximum(), 0u);
  EXPECT_EQ(h.minimum(), 0u);
}

// The estimate names the class holding the true percentile of a known series.
TEST_F(Metrics, PercentilesAreTheClassOfTheTrueValue) {
  metrics::Histogram h;
  std::vector<uint32_t> series;
  for (uint32_t i = 1; i <= 200; ++i) series.push_back(i * 3);  // 3 .. 600 ms
  for (const uint32_t ms : series) h.record(ms);
  for (const uint8_t p : {1, 50, 95, 99, 100}) {
    SCOPED_TRACE(static_cast<int>(p));
    const size_t rank = (series.size() * p + 99) / 100;  // nearest rank, 1-based
    const uint32_t truth = series[rank - 1];
    uint32_t low = 0, high = 0;
    ASSERT_TRUE(h.percentileClass(p, low, high));
    EXPECT_LE(low, truth);
    EXPECT_GE(high, truth);
  }
}

TEST_F(Metrics, CountersAndPeaks) {
  metrics::add(metrics::Counter::MemoryFallbacks);
  metrics::add(metrics::Counter::MemoryFallbacks, 2);
  EXPECT_EQ(metrics::value(metrics::Counter::MemoryFallbacks), 3u);
  EXPECT_STREQ(metrics::counterName(metrics::Counter::LookaheadDiscarded), "lookahead_discarded");

  metrics::noteAllocFailure(100, 0x4);
  metrics::noteAllocFailure(5000, 0x400);
  metrics::noteAllocFailure(40, 0x8);
  EXPECT_EQ(metrics::value(metrics::Counter::AllocFailures), 3u);
  EXPECT_EQ(metrics::largestAllocFailure(), 5000u);
  EXPECT_EQ(metrics::largestAllocFailureCaps(), 0x400u);

  metrics::fileOpened();
  metrics::fileOpened();
  metrics::fileOpened();
  metrics::fileClosed();
  EXPECT_EQ(metrics::filesOpen(), 2u);
  EXPECT_EQ(metrics::filesOpenPeak(), 3u);
  EXPECT_EQ(metrics::value(metrics::Counter::FilesOpened), 3u);

  // A reset keeps what is open now as the new peak, and never counts below zero.
  metrics::reset();
  EXPECT_EQ(metrics::filesOpenPeak(), 2u);
  for (int i = 0; i < 5; ++i) metrics::fileClosed();
  EXPECT_EQ(metrics::filesOpen(), 0u);
  EXPECT_EQ(metrics::value(metrics::Counter::AllocFailures), 0u);
}

TEST_F(Metrics, ResetKeepsTheSilentRestartCount) {
  metrics::add(metrics::Counter::SilentRestarts, 4);
  metrics::reset();
  EXPECT_EQ(metrics::value(metrics::Counter::SilentRestarts), 4u);
  metrics::add(metrics::Counter::SilentRestarts, UINT32_MAX - 3);  // wrap back to 0 for the next case
}

TEST_F(Metrics, CountsFromSeveralThreads) {
  metrics::Histogram h;
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; ++t) {
    threads.emplace_back([&h, t] {
      for (uint32_t i = 0; i < 10000; ++i) {
        metrics::add(metrics::Counter::FilesOpened);
        metrics::fileOpened();
        metrics::fileClosed();
        h.record(i % 1000 + static_cast<uint32_t>(t));
      }
    });
  }
  for (auto& thread : threads) thread.join();
  EXPECT_EQ(metrics::value(metrics::Counter::FilesOpened), 80000u);  // 2 per iteration
  EXPECT_EQ(metrics::filesOpen(), 0u);
  EXPECT_LE(metrics::filesOpenPeak(), 4u);
  EXPECT_EQ(h.count(), 40000u);
  uint64_t inClasses = 0;
  for (size_t c = 0; c < metrics::Histogram::CLASSES; ++c) inClasses += h.classCount(c);
  EXPECT_EQ(inClasses, 40000u);
  EXPECT_EQ(h.minimum(), 0u);
  EXPECT_EQ(h.maximum(), 1002u);
}

TEST_F(Metrics, TimedMeasuresAreOffByDefault) {
  EXPECT_FALSE(metrics::timedEnabled());
  metrics::setTimedEnabled(true);
  EXPECT_TRUE(metrics::timedEnabled());
}

}  // namespace
