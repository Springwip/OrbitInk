// The download index on a card that fails on purpose. The index is what lets the device scan
// recognise a downloaded book whose file name differs from its title, so a save that cannot
// complete must leave the previous index, and an index the card fails to give back must never
// be replaced by one holding only the newest downloads.
#include <BookOrbitDownloadIndex.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {
const std::string INDEX = "/.orbitink/bookorbit_downloads.bin";
const std::string TMP = "/.orbitink/bookorbit_downloads.tmp";
const std::string BACKUP = "/.orbitink/bookorbit_downloads.bak";

std::string bookPath(const int i) { return "/Books/Book " + std::to_string(i) + ".epub"; }

void download(const int i) {
  Storage.put(bookPath(i), std::vector<uint8_t>(100 + i, 'x'));
  BookOrbitDownloadIndex::record(i, bookPath(i));
}

// The downloads found again, as a reboot would: their book ids, or {-1} when the index does not read.
std::vector<int> recorded(const int upTo) {
  std::vector<int> found;
  for (int i = 1; i <= upTo; ++i) {
    std::string path;
    if (BookOrbitDownloadIndex::lookup(i, path)) found.push_back(i);
  }
  return found;
}

void clearFaults() {
  auto& card = Storage.faults();
  card.cardFreeBytes = -1;
  card.powerCutAfter = -1;
  card.failOpenRead.clear();
  card.failOpenWrite.clear();
  card.failSync.clear();
  card.failClose.clear();
  card.failRename.clear();
  card.failRemove.clear();
  card.readErrorAt.clear();
}

class DownloadIndexFaults : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.faults().folders.insert("/.orbitink");
    download(1);
    download(2);
    ASSERT_EQ(recorded(3), (std::vector<int>{1, 2}));
  }
};
}  // namespace

TEST_F(DownloadIndexFaults, EverySaveFailureKeepsThePreviousIndex) {
  for (int fault = 0; fault < 7; ++fault) {
    SCOPED_TRACE(fault);
    SetUp();
    auto& card = Storage.faults();
    Storage.put(bookPath(3), std::vector<uint8_t>(103, 'x'));
    if (fault == 0) card.cardFreeBytes = 0;   // full card
    if (fault == 1) card.cardFreeBytes = 30;  // the new index gets only its first bytes
    if (fault == 2) card.failOpenWrite = {TMP};
    if (fault == 3) card.failSync = {TMP};
    if (fault == 4) card.failClose = {TMP};
    if (fault == 5) card.failRename = {TMP};
    if (fault == 6) card.failRename = {INDEX};
    BookOrbitDownloadIndex::record(3, bookPath(3));
    clearFaults();
    EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
  }
}

TEST_F(DownloadIndexFaults, PowerCutAtAnyStepKeepsTheOldOrTheNewIndex) {
  for (long cut = 0; cut < 40; ++cut) {
    SCOPED_TRACE(cut);
    SetUp();
    Storage.put(bookPath(3), std::vector<uint8_t>(103, 'x'));
    Storage.faults().powerCutAfter = cut;
    BookOrbitDownloadIndex::record(3, bookPath(3));
    clearFaults();
    const auto found = recorded(3);
    EXPECT_TRUE(found == (std::vector<int>{1, 2}) || found == (std::vector<int>{1, 2, 3}));
    if (cut == 39) EXPECT_EQ(found, (std::vector<int>{1, 2, 3}));
  }
}

TEST_F(DownloadIndexFaults, UnopenableIndexIsNotReplacedByTheNewestDownload) {
  const auto saved = *Storage.bytes(INDEX);
  Storage.faults().failOpenRead = {INDEX};
  download(3);
  EXPECT_EQ(*Storage.bytes(INDEX), saved);
  clearFaults();
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
}

TEST_F(DownloadIndexFaults, UnopenableIndexKeepsItsBackupToo) {
  // A save cut between its two renames left the previous index as the backup, and the new one
  // does not open: neither may be thrown away.
  Storage.faults().files[BACKUP] = std::make_shared<fault_storage::Data>(*Storage.faults().files[INDEX]);
  Storage.faults().failOpenRead = {INDEX};
  download(3);
  EXPECT_NE(Storage.bytes(BACKUP), nullptr);
  clearFaults();
  Storage.faults().files.erase(INDEX);
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
}

TEST_F(DownloadIndexFaults, HeaderReadErrorIsNotTakenForAnotherServersIndex) {
  const auto saved = *Storage.bytes(INDEX);
  Storage.faults().readErrorAt[INDEX] = 2;  // the magic itself does not read
  download(3);
  EXPECT_EQ(*Storage.bytes(INDEX), saved);
  clearFaults();
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
}

TEST_F(DownloadIndexFaults, RecordReadErrorStopsTheRewrite) {
  const auto saved = *Storage.bytes(INDEX);
  Storage.faults().readErrorAt[INDEX] = 20;  // inside the first record
  download(3);
  EXPECT_EQ(*Storage.bytes(INDEX), saved);
  clearFaults();
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
}

TEST_F(DownloadIndexFaults, RebootWithLeftoversKeepsTheIndex) {
  // Only the backup survived; a stale temporary file sits beside it.
  Storage.faults().files[BACKUP] = Storage.faults().files[INDEX];
  Storage.faults().files.erase(INDEX);
  Storage.put(TMP, {'B', 'O', 'D', '2'});
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2}));
  download(3);
  EXPECT_EQ(recorded(3), (std::vector<int>{1, 2, 3}));
}
