#include <gtest/gtest.h>

#include "ChapterGroupEstimate.h"

namespace {
constexpr uint64_t U = 256;  // PageCountEstimator::kUnitsPerPage

struct Result {
  bool resolved;
  int page;
  int count;
  float progress;
  bool estimated;
};

Result resolve(const ChapterGroupEstimate& estimate, const ChapterGroupEstimate::Current& current) {
  Result result{false, -7, -9, -1.0f, false};
  result.resolved = estimate.resolve(current, result.page, result.count, result.progress, result.estimated);
  return result;
}

// A group of three spine items: one known before the current one, one after it.
ChapterGroupEstimate knownGroup() {
  ChapterGroupEstimate estimate;
  estimate.valid = true;
  estimate.knownSiblingNonImageUnits = 30 * U;  // 10 pages before, 20 after
  estimate.knownSiblingBytes = 9000;
  estimate.precedingKnownNonImageUnits = 10 * U;
  return estimate;
}

ChapterGroupEstimate::Current currentItem(const int page) {
  ChapterGroupEstimate::Current current;
  current.bytes = 3000;
  current.nonImageUnits = 12 * U;
  current.page = page;
  return current;
}
}  // namespace

TEST(ChapterGroupEstimate, NothingToProjectLeavesTheChapterValues) {
  const ChapterGroupEstimate empty;
  const Result result = resolve(empty, ChapterGroupEstimate::Current{});
  EXPECT_FALSE(result.resolved);
  EXPECT_EQ(result.page, -7);
  EXPECT_EQ(result.count, -9);
}

TEST(ChapterGroupEstimate, KnownSiblingsAddTheirPages) {
  const Result result = resolve(knownGroup(), currentItem(4));
  ASSERT_TRUE(result.resolved);
  EXPECT_EQ(result.count, 42);  // 10 + 12 + 20
  EXPECT_EQ(result.page, 15);   // 10 pages before, then the fifth page of this item
  EXPECT_FLOAT_EQ(result.progress, 14.0f / 42.0f);
  EXPECT_FALSE(result.estimated);
}

TEST(ChapterGroupEstimate, AnyUnfinishedPartIsEstimated) {
  auto building = currentItem(0);
  building.building = true;
  EXPECT_TRUE(resolve(knownGroup(), building).estimated);
  auto partial = currentItem(0);
  partial.partial = true;
  EXPECT_TRUE(resolve(knownGroup(), partial).estimated);
  auto group = knownGroup();
  group.siblingEstimateUsed = true;
  EXPECT_TRUE(resolve(group, currentItem(0)).estimated);
  group = knownGroup();
  group.unknownSiblingCount = 1;
  EXPECT_TRUE(resolve(group, currentItem(0)).estimated);
}

TEST(ChapterGroupEstimate, UnknownSiblingLargerThanTheKnownPartIsProjectedByBytes) {
  auto group = knownGroup();
  group.unknownSiblingBytes = 24000;  // twice the known 12 000 bytes
  group.unknownSiblingCount = 1;
  const Result result = resolve(group, currentItem(0));
  EXPECT_EQ(result.count, 42 + 84);  // 42 known pages, projected twice over
  EXPECT_TRUE(result.estimated);
}

TEST(ChapterGroupEstimate, UnknownSiblingCountsAtLeastOnePageEach) {
  auto group = knownGroup();
  group.knownSiblingNonImageUnits = 0;
  group.precedingKnownNonImageUnits = 0;
  group.unknownSiblingBytes = 1;
  group.unknownSiblingCount = 5;
  auto current = currentItem(0);
  current.nonImageUnits = U;
  EXPECT_EQ(resolve(group, current).count, 6);
}

// Current behaviour, kept unchanged by the extraction (observation O-BAR-1 of the
// architecture register): PageCountEstimator::projectNonImageUnits() returns the known units
// as they are when the unknown bytes do not exceed the known bytes, so an unknown sibling
// smaller than the known part counts as many pages as the whole known part.
TEST(ChapterGroupEstimate, SmallUnknownSiblingCountsAsTheWholeKnownPart) {
  auto group = knownGroup();
  group.unknownSiblingBytes = 1200;  // a tenth of the known bytes
  group.unknownSiblingCount = 1;
  EXPECT_EQ(resolve(group, currentItem(0)).count, 42 + 42);
}

TEST(ChapterGroupEstimate, ImagePagesAreNotProjected) {
  auto group = knownGroup();
  group.knownSiblingImageUnits = 4 * U;
  group.precedingKnownImageUnits = 4 * U;
  group.unknownSiblingBytes = 24000;
  group.unknownSiblingCount = 1;
  const Result result = resolve(group, currentItem(0));
  EXPECT_EQ(result.count, 4 + 42 + 84);
  EXPECT_EQ(result.page, 4 + 10 + 1);
}

TEST(ChapterGroupEstimate, PageStaysWithinTheCountAndTheCountWithinTheLimit) {
  auto past = currentItem(500);
  EXPECT_EQ(resolve(knownGroup(), past).page, 42);
  auto group = knownGroup();
  group.unknownSiblingBytes = 4000000000u;
  group.unknownSiblingCount = 60000;
  EXPECT_EQ(resolve(group, currentItem(0)).count, 60000);
  ChapterGroupEstimate tiny;
  ChapterGroupEstimate::Current current;
  current.bytes = 100;
  current.nonImageUnits = U / 2;
  const Result result = resolve(tiny, current);
  EXPECT_EQ(result.count, 1);
  EXPECT_EQ(result.page, 1);
}
