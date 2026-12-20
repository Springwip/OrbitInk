// BookOrbitDeviceScan under storage and index faults (beta.5 mission, lot 1).
#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "BookOrbitDeviceScan.h"
#include "BookOrbitDownloadIndex.h"
#include "BookOrbitSyncClient.h"
#include "HalStorage.h"
#include "KOReaderDocumentId.h"
#include "LibraryIndexFile.h"

namespace {
constexpr char STATE[] = "/.orbitink/bookorbit_recognition.bin";
constexpr char STATE_TMP[] = "/.orbitink/bookorbit_recognition.tmp";
constexpr char STATE_BAK[] = "/.orbitink/bookorbit_recognition.bin.bak";
constexpr char WORK[] = "/.orbitink/bookorbit_scan.bin";
constexpr size_t STATE_WATERMARK_AT = 8;  // magic, server CRC
constexpr size_t STATE_COUNT_AT = 44;     // + watermark, reserved, library token

uint16_t u16At(const std::vector<uint8_t>& bytes, size_t at) {
  uint16_t v;
  std::memcpy(&v, bytes.data() + at, sizeof(v));
  return v;
}
uint32_t u32At(const std::vector<uint8_t>& bytes, size_t at) {
  uint32_t v;
  std::memcpy(&v, bytes.data() + at, sizeof(v));
  return v;
}

class DeviceScan : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    library::indexedBooks.clear();
    library::indexNextFirstSeen = 0;
    library::failRecord.clear();
    library::failPath.clear();
    library::failDisplayText.clear();
    BookOrbitDownloadIndex::recorded.clear();
    BookOrbitDownloadIndex::unreadable = false;
    BookOrbitSyncClient::recognised.clear();
    BookOrbitSyncClient::asked.clear();
    BookOrbitSyncClient::offline = false;
    BookOrbitSyncClient::libraryVersion = "v1";
    KOReaderDocumentId::unreadable.clear();
    KOReaderDocumentId::calls = 0;
  }

  // A book on the card and in the Library index, arrived next. The server recognises it
  // unless `recognised` is false (then it is remembered, and the first remembered batch is
  // asked about again on every pass, to learn whether the server's library changed).
  uint16_t addBook(const std::string& path, const bool recognised = true, uint32_t size = 1000) {
    if (recognised) BookOrbitSyncClient::recognised[hashOf(path)] = 100 + library::indexedBooks.size();
    const uint16_t ordinal = static_cast<uint16_t>(library::indexedBooks.size());
    Storage.put(path, std::vector<uint8_t>(size, 'x'));
    library::indexedBooks.push_back({path, "Title " + path, "Author", size, library::indexNextFirstSeen});
    library::indexNextFirstSeen++;
    return ordinal;
  }
  static std::string hashOf(const std::string& path) { return KOReaderDocumentId::calculate(path); }
  static void pass() {
    BookOrbitDeviceScan::prepare(nullptr, nullptr);
    BookOrbitDeviceScan::run(nullptr, nullptr);
  }
  static size_t timesAsked(const std::string& path) {
    const std::string hash = hashOf(path);
    size_t n = 0;
    for (const auto& asked : BookOrbitSyncClient::asked) n += asked == hash;
    return n;
  }
  static std::vector<uint8_t> state() {
    const auto* bytes = Storage.bytes(STATE);
    return bytes ? *bytes : std::vector<uint8_t>();
  }
};

// --- 1.1: a book that could not be prepared is not left behind the watermark --------------

TEST_F(DeviceScan, FirstPassAsksAboutEveryBookAndRemembersTheUnrecognised) {
  addBook("/a.epub");
  addBook("/b.epub", false);
  pass();
  EXPECT_EQ(timesAsked("/a.epub"), 1u);
  EXPECT_EQ(timesAsked("/b.epub"), 1u);
  EXPECT_EQ(BookOrbitDownloadIndex::recorded[100], "/a.epub");
  const auto bytes = state();
  ASSERT_GE(bytes.size(), STATE_COUNT_AT + 4);
  EXPECT_EQ(u16At(bytes, STATE_WATERMARK_AT), 2u);
  EXPECT_EQ(u32At(bytes, STATE_COUNT_AT), 1u);  // /b.epub, unrecognised
}

#define EXPECT_BOOK_RETRIED(failStep, healStep)                                       \
  do {                                                                                \
    addBook("/a.epub");                                                               \
    const uint16_t broken = addBook("/b.epub");                                       \
    addBook("/c.epub");                                                               \
    (void)broken;                                                                     \
    failStep;                                                                         \
    pass();                                                                           \
    EXPECT_EQ(timesAsked("/b.epub"), 0u);                                             \
    EXPECT_EQ(timesAsked("/a.epub"), 1u);                                             \
    EXPECT_EQ(timesAsked("/c.epub"), 1u);                                             \
    healStep;                                                                         \
    pass();                                                                           \
    EXPECT_EQ(timesAsked("/b.epub"), 1u) << "the book was left behind the watermark"; \
    EXPECT_EQ(timesAsked("/a.epub"), 1u) << "a book already handled was asked again"; \
    EXPECT_EQ(timesAsked("/c.epub"), 1u) << "a book already handled was asked again"; \
  } while (0)

TEST_F(DeviceScan, UnreadableIndexRecordIsRetried) {
  EXPECT_BOOK_RETRIED(library::failRecord.insert(broken), library::failRecord.clear());
}
TEST_F(DeviceScan, UnreadablePathIsRetried) {
  EXPECT_BOOK_RETRIED(library::failPath.insert(broken), library::failPath.clear());
}
TEST_F(DeviceScan, UnreadableBookHashIsRetried) {
  EXPECT_BOOK_RETRIED(KOReaderDocumentId::unreadable.insert("/b.epub"), KOReaderDocumentId::unreadable.clear());
}
TEST_F(DeviceScan, UnreadableDisplayTextIsRetried) {
  EXPECT_BOOK_RETRIED(library::failDisplayText.insert(broken), library::failDisplayText.clear());
}

TEST_F(DeviceScan, PermanentlyUnreadableBookStopsHoldingTheWatermark) {
  addBook("/a.epub");
  addBook("/b.epub");
  KOReaderDocumentId::unreadable.insert("/a.epub");
  for (int i = 0; i < 6; ++i) pass();
  const size_t triesAfterSix = KOReaderDocumentId::calls;
  for (int i = 0; i < 6; ++i) pass();
  EXPECT_EQ(KOReaderDocumentId::calls, triesAfterSix) << "a broken book is hashed on every pass, for ever";
  EXPECT_EQ(timesAsked("/b.epub"), 1u);
  EXPECT_EQ(u16At(state(), STATE_WATERMARK_AT), 2u);
}

TEST_F(DeviceScan, NothingNewMeansNothingIsReadAgain) {
  addBook("/a.epub");
  pass();
  const size_t hashes = KOReaderDocumentId::calls;
  pass();
  pass();
  EXPECT_EQ(KOReaderDocumentId::calls, hashes);
  EXPECT_EQ(timesAsked("/a.epub"), 1u);
}

// --- 1.2 / 1.3: the state is replaced only by a complete, published one -----------------------

TEST_F(DeviceScan, FailedRenameKeepsThePreviousState) {
  addBook("/a.epub", false);
  pass();
  const auto before = state();
  ASSERT_FALSE(before.empty());
  addBook("/b.epub");
  Storage.faults().failRename.insert(STATE_TMP);
  pass();
  EXPECT_EQ(state(), before) << "the remembered books were lost with the old state";
}

TEST_F(DeviceScan, PowerCutAtAnyStepLeavesAValidStateForTheNextPass) {
  // Cut the power after each of the first mutating steps of a pass that adds a remembered
  // book; the next pass must find the previous state or the new one, never neither.
  for (long cut = 0; cut < 40; ++cut) {
    SetUp();
    addBook("/a.epub", false);
    pass();
    ASSERT_EQ(u32At(state(), STATE_COUNT_AT), 1u);
    addBook("/b.epub", false);
    Storage.faults().powerCutAfter = cut;
    pass();
    Storage.faults().powerCutAfter = -1;
    const size_t hashesBefore = KOReaderDocumentId::calls;
    pass();  // the next boot's pass
    // At most /b.epub again: a lost state would hash the whole Library again.
    EXPECT_LE(KOReaderDocumentId::calls - hashesBefore, 1u) << "full rescan after a cut at step " << cut;
    const auto after = state();
    ASSERT_GE(after.size(), STATE_COUNT_AT + 4) << "no state after a cut at step " << cut;
    EXPECT_EQ(u32At(after, STATE_COUNT_AT), 2u) << "cut at step " << cut;
    EXPECT_EQ(Storage.bytes(STATE_BAK), nullptr) << "cut at step " << cut;
    EXPECT_EQ(Storage.bytes(STATE_TMP), nullptr) << "cut at step " << cut;
  }
}

TEST_F(DeviceScan, UnwrittenRecordNeverReplacesTheState) {
  for (int i = 0; i < 5; ++i) addBook("/r" + std::to_string(i) + ".epub", false);
  pass();  // 5 remembered
  const auto before = state();
  ASSERT_EQ(u32At(before, STATE_COUNT_AT), 5u);
  BookOrbitSyncClient::libraryVersion = "v2";  // the remembered ones are asked about again
  Storage.faults().cardFreeBytes = 120;        // the new state does not fit
  pass();
  EXPECT_EQ(state(), before);
}

TEST_F(DeviceScan, OldStateReadErrorKeepsTheRememberedBooks) {
  for (int i = 0; i < 5; ++i) addBook("/r" + std::to_string(i) + ".epub", false);
  pass();
  const auto before = state();
  addBook("/new.epub");
  Storage.faults().readErrorAt[STATE] = 100;  // an I/O error inside the old state's records
  pass();
  Storage.faults().readErrorAt.clear();
  const auto after = state();
  ASSERT_GE(after.size(), STATE_COUNT_AT + 4);
  EXPECT_GE(u32At(after, STATE_COUNT_AT), 5u) << "an I/O error dropped remembered books";
}

TEST_F(DeviceScan, UnopenableOldStateIsNotTakenForAMissingOne) {
  for (int i = 0; i < 3; ++i) addBook("/r" + std::to_string(i) + ".epub", false);
  pass();
  const auto before = state();
  addBook("/new.epub", false);
  Storage.faults().failOpenRead.insert(STATE);
  pass();
  Storage.faults().failOpenRead.clear();
  EXPECT_EQ(state(), before);
  pass();
  EXPECT_EQ(u32At(state(), STATE_COUNT_AT), 4u);
}

TEST_F(DeviceScan, TemporarilyUnopenableRememberedBookIsKept) {
  addBook("/a.epub", false);
  addBook("/b.epub", false);
  pass();
  ASSERT_EQ(u32At(state(), STATE_COUNT_AT), 2u);
  BookOrbitSyncClient::libraryVersion = "v2";
  Storage.faults().failOpenRead.insert("/a.epub");
  pass();
  Storage.faults().failOpenRead.clear();
  EXPECT_EQ(u32At(state(), STATE_COUNT_AT), 2u) << "a book briefly unreadable was forgotten";
}

TEST_F(DeviceScan, RemovedRememberedBookIsForgotten) {
  addBook("/a.epub", false);
  addBook("/b.epub", false);
  pass();
  BookOrbitSyncClient::libraryVersion = "v2";
  Storage.remove("/a.epub");
  pass();
  EXPECT_EQ(u32At(state(), STATE_COUNT_AT), 1u);
}

TEST_F(DeviceScan, CorruptStateIsReadAsFresh) {
  addBook("/a.epub", false);
  Storage.put(STATE, std::vector<uint8_t>(20, 0xAB));
  pass();
  EXPECT_EQ(timesAsked("/a.epub"), 1u);
  EXPECT_EQ(u32At(state(), STATE_COUNT_AT), 1u);
}
}  // namespace
