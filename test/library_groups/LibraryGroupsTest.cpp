#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "LibraryGroups.h"

namespace {
struct Rows {
  std::vector<std::string> keys;
  int failAt = -1;
};

bool readKey(void* context, const uint16_t row, std::string& out) {
  auto* rows = static_cast<Rows*>(context);
  if (static_cast<int>(row) == rows->failAt) return false;
  out = rows->keys.at(row);
  return true;
}

// Rows in index series order: books without a series first, then each series by volume.
Rows seriesOrder() { return Rows{{"", "", "cartographes", "cartographes", "cycle", "cycle", "cycle", "verger"}}; }
}  // namespace

TEST(LibraryGroups, SeriesTabKeepsOneEntryPerSeries) {
  Rows rows = seriesOrder();
  uint16_t first[8]{};
  uint16_t length[8]{};
  const int count = library::groupSeriesRuns(8, false, &readKey, &rows, first, length);
  ASSERT_EQ(count, 3);
  EXPECT_EQ(first[0], 2);
  EXPECT_EQ(length[0], 2);
  EXPECT_EQ(first[1], 4);
  EXPECT_EQ(length[1], 3);
  EXPECT_EQ(first[2], 7);
  EXPECT_EQ(length[2], 1);  // a one-volume series is still a series
}

TEST(LibraryGroups, AllTabKeepsBooksWithoutSeries) {
  Rows rows = seriesOrder();
  uint16_t first[8]{};
  uint16_t length[8]{};
  const int count = library::groupSeriesRuns(8, true, &readKey, &rows, first, length);
  ASSERT_EQ(count, 5);
  EXPECT_EQ(first[0], 0);
  EXPECT_EQ(length[0], 1);
  EXPECT_EQ(first[1], 1);
  EXPECT_EQ(length[1], 1);
  EXPECT_EQ(length[2], 2);
  EXPECT_EQ(length[3], 3);
  EXPECT_EQ(length[4], 1);
}

TEST(LibraryGroups, ASeriesSplitByABookWithoutSeriesStartsAgain) {
  // Never expected from the index, but a run only ever joins neighbours.
  Rows rows{{"cycle", "", "cycle"}};
  uint16_t first[3]{};
  uint16_t length[3]{};
  EXPECT_EQ(library::groupSeriesRuns(3, false, &readKey, &rows, first, length), 2);
}

TEST(LibraryGroups, ReadFailureIsReported) {
  Rows rows = seriesOrder();
  rows.failAt = 5;
  uint16_t first[8]{};
  uint16_t length[8]{};
  EXPECT_EQ(library::groupSeriesRuns(8, true, &readKey, &rows, first, length), -1);
}

TEST(LibraryGroups, EmptyLibraryHasNoEntries) {
  Rows rows;
  EXPECT_EQ(library::groupSeriesRuns(0, true, &readKey, &rows, nullptr, nullptr), 0);
}

TEST(LibraryGroups, AllTabSortsStacksAndBooksByShownName) {
  // Entries: two books ("ember", "garden"), then series "cartographes", "cycle".
  uint16_t first[4] = {0, 1, 2, 4};
  uint16_t length[4] = {1, 1, 2, 3};
  constexpr size_t KEY = 16;
  char keys[4 * KEY]{};
  const char* names[] = {"ember and ash", "garden in winter", "cartographes", "cycle des phares"};
  for (int i = 0; i < 4; ++i) memcpy(keys + i * KEY, names[i], std::min<size_t>(strlen(names[i]), KEY));
  uint16_t order[4];
  uint16_t sortedFirst[4];
  uint16_t sortedLength[4];
  library::sortEntriesByKey(4, keys, KEY, order, first, length, sortedFirst, sortedLength);
  EXPECT_EQ(first[0], 2);  // cartographes
  EXPECT_EQ(first[1], 4);  // cycle des phares
  EXPECT_EQ(first[2], 0);  // ember and ash
  EXPECT_EQ(first[3], 1);  // garden in winter
  EXPECT_EQ(length[0], 2);
  EXPECT_EQ(length[1], 3);
}

TEST(LibraryGroups, EqualKeysKeepTheirOrder) {
  uint16_t first[3] = {5, 3, 9};
  uint16_t length[3] = {1, 1, 1};
  char keys[3 * 4]{};
  uint16_t order[3];
  uint16_t sortedFirst[3];
  uint16_t sortedLength[3];
  library::sortEntriesByKey(3, keys, 4, order, first, length, sortedFirst, sortedLength);
  EXPECT_EQ(first[0], 5);
  EXPECT_EQ(first[1], 3);
  EXPECT_EQ(first[2], 9);
}

TEST(LibraryGroups, MissingVolumesTakeTheirPlaceBetweenTheOthers) {
  // Volumes 1, 3, unnumbered, 6: volumes 2, 4 and 5 are missing.
  const int numbers[] = {1, 3, -1, 6};
  const auto read = [](void* context, const uint16_t volume) { return static_cast<const int*>(context)[volume]; };
  library::MissingVolume missing[4]{};
  ASSERT_EQ(library::missingVolumes(4, read, const_cast<int*>(numbers), missing, 4), 3);
  EXPECT_EQ(missing[0].number, 2);
  EXPECT_EQ(missing[0].row, 1);
  EXPECT_EQ(missing[1].number, 4);
  EXPECT_EQ(missing[1].row, 4);
  EXPECT_EQ(missing[2].number, 5);
  EXPECT_EQ(missing[2].row, 5);
  EXPECT_EQ(library::missingVolumes(4, read, const_cast<int*>(numbers), missing, 2), 2);
}

TEST(LibraryGroups, ACompleteSeriesHasNoMissingVolume) {
  const int numbers[] = {2, 3, 3, 4};
  const auto read = [](void* context, const uint16_t volume) { return static_cast<const int*>(context)[volume]; };
  library::MissingVolume missing[4]{};
  EXPECT_EQ(library::missingVolumes(4, read, const_cast<int*>(numbers), missing, 4), 0);
}
