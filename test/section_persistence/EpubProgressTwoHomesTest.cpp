#include <gtest/gtest.h>

#include "BookContentIdStub.h"
#include "activities/reader/EpubReaderUtils.h"

namespace {
// The fork's second progress home, next to the path-keyed one upstream's
// EpubProgressPersistenceTest covers.
class EpubProgressTwoHomesTest : public testing::Test {
 protected:
  Epub epub{"/books/test.epub", "/cache"};
  void SetUp() override {
    Storage.reset();
    BookContentIdStub::stateDir = "/state";
  }
  void TearDown() override { BookContentIdStub::stateDir.clear(); }
};

TEST_F(EpubProgressTwoHomesTest, EverySaveReachesBothHomes) {
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 123));
  EXPECT_EQ(Storage.writeOpens, 2U);
  EXPECT_EQ(Storage.bytes("/cache/progress.bin"), Storage.bytes("/state/progress.bin"));
}

TEST_F(EpubProgressTwoHomesTest, IdenticalSavesWriteNeitherHome) {
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 123));
  const auto writes = Storage.writeOpens;
  const auto removes = Storage.removes;
  const auto renames = Storage.renames;
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 123));
  EXPECT_EQ(Storage.writeOpens, writes);
  EXPECT_EQ(Storage.removes, removes);
  EXPECT_EQ(Storage.renames, renames);
}

TEST_F(EpubProgressTwoHomesTest, OnlyTheHomeThatFellBehindIsRewritten) {
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 123));
  // A move or a cache clear leaves the content-keyed copy alone and drops the other.
  Storage.remove("/cache/progress.bin");
  const auto writes = Storage.writeOpens;
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 123));
  EXPECT_EQ(Storage.writeOpens, writes + 1);
  EXPECT_EQ(Storage.bytes("/cache/progress.bin"), Storage.bytes("/state/progress.bin"));
}

TEST_F(EpubProgressTwoHomesTest, TheFurtherCopyWinsOnLoad) {
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 3, 4, 10, 900));
  const auto further = Storage.bytes("/state/progress.bin");
  // Stock firmware only writes the path-keyed copy; an older position there must not rewind.
  BookContentIdStub::stateDir.clear();
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 2, 10, 100));
  BookContentIdStub::stateDir = "/state";
  EXPECT_EQ(Storage.bytes("/state/progress.bin"), further);

  EpubReaderUtils::Progress progress;
  ASSERT_TRUE(EpubReaderUtils::loadProgress(epub, progress));
  EXPECT_EQ(progress.spineIndex, 3);
  EXPECT_EQ(progress.pageNumber, 4);
}
}  // namespace

namespace {
class EpubProgressResetTest : public testing::Test {
 protected:
  Epub epub{"/books/test.epub", "/cache"};
  void SetUp() override {
    Storage.reset();
    BookContentIdStub::stateDir = "/state";
  }
  void TearDown() override { BookContentIdStub::stateDir.clear(); }
};

// What the A4 showed (19/12, "Dark Matter" stuck at 1 %): clearing the render cache drops
// the path-keyed copy only, and the content-keyed one brings the position back.
TEST_F(EpubProgressResetTest, ACacheClearAloneKeepsThePosition) {
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 3, 10, 200));
  Storage.remove("/cache/progress.bin");
  Storage.remove("/cache/progress.bin.bak");
  EpubReaderUtils::Progress progress;
  ASSERT_TRUE(EpubReaderUtils::loadProgress(epub, progress));
  EXPECT_EQ(progress.spineIndex, 1);
  EXPECT_EQ(progress.pageNumber, 3);
}

TEST_F(EpubProgressResetTest, ResetForgetsBothHomesAndBothSlots) {
  // Two saves fill both slots of both homes.
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 1, 3, 10, 200));
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 2, 0, 12, 10));
  ASSERT_TRUE(Storage.exists("/cache/progress.bin.bak"));
  ASSERT_TRUE(Storage.exists("/state/progress.bin.bak"));

  ASSERT_TRUE(EpubReaderUtils::clearProgress(epub));
  for (const char* path :
       {"/cache/progress.bin", "/cache/progress.bin.bak", "/state/progress.bin", "/state/progress.bin.bak"}) {
    EXPECT_FALSE(Storage.exists(path)) << path;
  }
  EpubReaderUtils::Progress progress;
  EXPECT_FALSE(EpubReaderUtils::loadProgress(epub, progress));

  // The next save starts a fresh pair of slots at the new position.
  ASSERT_TRUE(EpubReaderUtils::saveProgress(epub, 0, 0, 4, 0));
  ASSERT_TRUE(EpubReaderUtils::loadProgress(epub, progress));
  EXPECT_EQ(progress.spineIndex, 0);
  EXPECT_EQ(progress.pageNumber, 0);
}

TEST_F(EpubProgressResetTest, ResetWithoutAnyPositionSucceeds) {
  EXPECT_TRUE(EpubReaderUtils::clearProgress(epub));
  BookContentIdStub::stateDir.clear();
  EXPECT_TRUE(EpubReaderUtils::clearProgress(epub));
}
}  // namespace
