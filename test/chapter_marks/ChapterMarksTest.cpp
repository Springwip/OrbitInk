#include <gtest/gtest.h>

#include <vector>

#include "util/ChapterMarks.h"

using ChapterMarks::Entry;

namespace {
std::vector<uint16_t> marksFor(const std::vector<Entry>& entries) {
  std::vector<uint16_t> marks;
  ChapterMarks::select(entries, marks);
  return marks;
}
}  // namespace

TEST(ChapterMarks, KeepsSortedUniqueInnerMarks) {
  EXPECT_EQ(marksFor({{1, 500}, {1, 0}, {1, 250}, {1, 250}, {1, 1000}, {1, 750}}),
            (std::vector<uint16_t>{250, 500, 750}));
}

TEST(ChapterMarks, UsesTheDeepestLevelThatStaysReadable) {
  // Two parts, each with three chapters: the chapters show, not only the parts.
  const std::vector<Entry> entries = {{1, 100}, {2, 150}, {2, 300}, {2, 450}, {1, 500}, {2, 650}, {2, 800}};
  EXPECT_EQ(marksFor(entries), (std::vector<uint16_t>{100, 150, 300, 450, 500, 650, 800}));
}

TEST(ChapterMarks, StopsBeforeALevelWithTooManyMarks) {
  std::vector<Entry> entries = {{1, 300}, {1, 600}};
  for (uint16_t mark = 10; mark < 1000; mark += 10) entries.push_back({2, mark});  // 99 sub-entries
  EXPECT_EQ(marksFor(entries), (std::vector<uint16_t>{300, 600}));
}

TEST(ChapterMarks, KeepsALongTopLevelUpToTheHardCap) {
  std::vector<Entry> sixty;
  for (uint16_t i = 1; i <= 60; ++i) sixty.push_back({1, static_cast<uint16_t>(i * 16)});
  EXPECT_EQ(marksFor(sixty).size(), 60u);

  std::vector<Entry> tooMany;
  for (uint16_t i = 1; i <= 120; ++i) tooMany.push_back({1, static_cast<uint16_t>(i * 8)});
  EXPECT_TRUE(marksFor(tooMany).empty());
}

TEST(ChapterMarks, NoContentsGivesNoMarks) { EXPECT_TRUE(marksFor({}).empty()); }
