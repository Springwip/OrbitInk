// lib/DiagnosticsMetrics/CardWrites: what the firmware asks the card to write, by family.
#include <gtest/gtest.h>

#include "CardWrites.h"

namespace {
using namespace metrics::card;

class CardWrites : public ::testing::Test {
 protected:
  void SetUp() override { reset(); }
};

TEST_F(CardWrites, FilesBelongToTheFamilyOfTheirData) {
  EXPECT_EQ(familyOf("/.orbitink/crossink-settings.json"), Family::Settings);
  EXPECT_EQ(familyOf("/.orbitink/crossink-settings.json.tmp"), Family::Settings);
  EXPECT_EQ(familyOf("/.orbitink/bookorbit.json"), Family::Settings);
  EXPECT_EQ(familyOf("/.orbitink/bookorbit_stats.bin"), Family::Reading);
  EXPECT_EQ(familyOf("/.orbitink/bookorbit_home.bin"), Family::Cache);
  EXPECT_EQ(familyOf("/.orbitink/bookmarks/1.bin"), Family::Reading);
  EXPECT_EQ(familyOf("/.orbitink/library.idx"), Family::Cache);
  EXPECT_EQ(familyOf("/.orbitink/diagnostics/system.log"), Family::Journal);
  EXPECT_EQ(familyOf("/.orbitink/sync.log"), Family::Journal);
  EXPECT_EQ(familyOf("/.orbitink/ota-update.bin"), Family::Transfer);
  EXPECT_EQ(familyOf("/Books/A novel.epub"), Family::Transfer);
  EXPECT_EQ(familyOf("/.orbitink/new-thing.bin"), Family::Other);
  EXPECT_EQ(familyOf(nullptr), Family::Other);
}

// A book's folder mixes the two: its chapters can be rebuilt, the reader's place cannot.
TEST_F(CardWrites, ABookFolderHoldsItsCacheAndTheReadersPlace) {
  EXPECT_EQ(familyOf("/.orbitink/epub_12/progress.bin"), Family::Reading);
  EXPECT_EQ(familyOf("/.orbitink/epub_12/stats.bin.tmp"), Family::Reading);
  EXPECT_EQ(familyOf("/.orbitink/txt_12/progress.bin"), Family::Reading);
  EXPECT_EQ(familyOf("/.orbitink/epub_12/sections/3.bin"), Family::Cache);
  EXPECT_EQ(familyOf("/.orbitink/epub_12"), Family::Cache);
}

TEST_F(CardWrites, OnlyTheFamiliesThatWroteAreDescribed) {
  char line[192];
  EXPECT_FALSE(describe(line, sizeof(line)));
  EXPECT_STREQ(line, "");
  fileWritten(Family::Settings);
  written(Family::Settings, 100);
  written(Family::Settings, 20);
  synced(Family::Settings);
  written(Family::Journal, 5);
  EXPECT_TRUE(describe(line, sizeof(line)));
  EXPECT_STREQ(line, "settings=1/120/2/1 journal=0/5/1/0");
  EXPECT_EQ(totals(Family::Settings).bytes, 120u);
}

TEST_F(CardWrites, ALineThatDoesNotFitEndsOnAWholeFamily) {
  for (size_t i = 0; i < static_cast<size_t>(Family::Count); ++i) {
    written(static_cast<Family>(i), 4000000000u);
    synced(static_cast<Family>(i), 4000000000u);
  }
  char line[64];
  EXPECT_TRUE(describe(line, sizeof(line)));
  EXPECT_STREQ(line, "settings=0/4000000000/1/4000000000");
}
}  // namespace
