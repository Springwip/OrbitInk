// The earlier reads of a book on a card that fails: "unreadable" must not look like "none".
#include <HalStorage.h>
#include <gtest/gtest.h>

#include "ReadHistoryFile.h"

TEST(ReadHistoryFaults, AnUnreadableHistoryIsToldFromNone) {
  Storage.reset();
  const std::string dir = "/book";
  bool unreadable = true;
  EXPECT_EQ(ReadHistoryFile::read(dir, &unreadable).count, 0);
  EXPECT_FALSE(unreadable);

  ReadHistory::History history;
  ReadHistory::PastRead read;
  read.readingSeconds = 3600;
  history.append(read);
  ASSERT_TRUE(ReadHistoryFile::write(dir, history));
  EXPECT_EQ(ReadHistoryFile::read(dir, &unreadable).count, 1);
  EXPECT_FALSE(unreadable);

  Storage.faults().readErrorAt[dir + "/reads.bin"] = 0;
  EXPECT_EQ(ReadHistoryFile::read(dir, &unreadable).count, 0);
  EXPECT_TRUE(unreadable);
  Storage.faults().readErrorAt.clear();
  Storage.faults().failOpenRead.insert(dir + "/reads.bin");
  ReadHistoryFile::read(dir, &unreadable);
  EXPECT_TRUE(unreadable);
}
