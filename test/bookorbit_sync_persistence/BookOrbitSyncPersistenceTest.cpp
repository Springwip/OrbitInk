// What the BookOrbit sync keeps on the card when the card misbehaves: the per-book queue of
// reading events waiting for upload (bookorbit_stats.bin) and Smart sync's marker
// (bookorbit_sync.bin). A failed read must never cost queued events, and a cut save must
// never cost the marker.

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "BookOrbitStatsQueue.h"
#include "BookOrbitStatsUpload.h"
#include "BookOrbitSyncClient.h"
#include "BookOrbitSyncMarkerFile.h"
#include "BookOrbitSyncReporter.h"
#include "HalStorage.h"

namespace {

const std::string kDir = "/.orbitink/book_0123";
const std::string kQueue = kDir + "/bookorbit_stats.bin";
const std::string kMarker = kDir + "/bookorbit_sync.bin";

std::vector<BookOrbitStatEvent> events(const size_t count, const uint32_t firstStart = 1'790'000'000) {
  std::vector<BookOrbitStatEvent> out(count);
  for (size_t i = 0; i < count; i++) {
    out[i].startTime = firstStart + static_cast<uint32_t>(i) * 60;
    out[i].durationSeconds = 30;
    out[i].page = static_cast<uint16_t>(i);
    out[i].totalPages = BookOrbitStatsQueue::PROGRESS_SCALE;
  }
  return out;
}

std::vector<uint8_t> bytesOf(const std::string& path) { return *Storage.files.at(path); }

class StatsQueue : public ::testing::Test {
 protected:
  void SetUp() override { Storage.reset(); }
};

// A record starts after the 4-byte header and is 16 bytes long.
constexpr size_t recordOffset(const size_t index) { return 4 + index * sizeof(BookOrbitStatEvent); }

}  // namespace

TEST_F(StatsQueue, AnUnreadableQueueIsKeptWhenASessionIsAppended) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(40)));
  const auto before = bytesOf(kQueue);

  cardFaults.failOpenPath = kQueue;
  EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(5)));
  EXPECT_EQ(bytesOf(kQueue), before);

  cardFaults = {};
  cardFaults.readErrorPath = kQueue;
  cardFaults.readErrorAt = 2;  // inside the header
  EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(5)));
  EXPECT_EQ(bytesOf(kQueue), before);

  cardFaults = {};
  EXPECT_EQ(BookOrbitStatsQueue::queuedCount(kDir), 40u);
}

TEST_F(StatsQueue, AnUnreadableHeaderIsKeptByEveryRead) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(10)));
  const auto before = bytesOf(kQueue);
  cardFaults.readErrorPath = kQueue;
  cardFaults.readErrorAt = 0;
  std::vector<BookOrbitStatEvent> out;
  EXPECT_FALSE(BookOrbitStatsQueue::readAll(kDir, out));
  EXPECT_FALSE(BookOrbitStatsQueue::readRange(kDir, 0, 25, out));
  EXPECT_TRUE(out.empty());
  EXPECT_EQ(bytesOf(kQueue), before);
}

TEST_F(StatsQueue, AQueueOfAnotherFormatIsStillReplaced) {
  Storage.files[kQueue] = std::make_shared<std::vector<uint8_t>>(std::vector<uint8_t>{'O', 'L', 'D', '0', 1, 2, 3});
  std::vector<BookOrbitStatEvent> out;
  EXPECT_TRUE(BookOrbitStatsQueue::readAll(kDir, out));
  EXPECT_TRUE(out.empty());
  EXPECT_FALSE(Storage.exists(kQueue.c_str()));

  Storage.files[kQueue] = std::make_shared<std::vector<uint8_t>>(std::vector<uint8_t>{'O', 'L', 'D', '0'});
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(3)));
  EXPECT_EQ(BookOrbitStatsQueue::queuedCount(kDir), 3u);
}

// The upload drains the queue 25 events at a time and clears it once every batch was
// accepted. 100 events with a read error inside the second batch: the batch must fail
// whole, never come back with 10 events and let the upload clear the 15 it never sent.
TEST_F(StatsQueue, ABatchCutByAReadErrorFailsWhole) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(100)));
  const auto before = bytesOf(kQueue);
  cardFaults.readErrorPath = kQueue;
  cardFaults.readErrorAt = recordOffset(35);

  std::vector<BookOrbitStatEvent> batch;
  ASSERT_TRUE(BookOrbitStatsQueue::readRange(kDir, 0, 25, batch));
  EXPECT_EQ(batch.size(), 25u);
  EXPECT_FALSE(BookOrbitStatsQueue::readRange(kDir, 25, 25, batch));
  EXPECT_TRUE(batch.empty());
  EXPECT_EQ(bytesOf(kQueue), before);

  // Also when the error falls inside a record, and for the whole-queue read.
  cardFaults.readErrorAt = recordOffset(30) + 7;
  EXPECT_FALSE(BookOrbitStatsQueue::readRange(kDir, 25, 25, batch));
  std::vector<BookOrbitStatEvent> all;
  EXPECT_FALSE(BookOrbitStatsQueue::readAll(kDir, all));
  EXPECT_TRUE(all.empty());

  cardFaults = {};
  size_t read = 0;
  for (size_t offset = 0; offset < 100; offset += 25) {
    ASSERT_TRUE(BookOrbitStatsQueue::readRange(kDir, offset, 25, batch));
    ASSERT_EQ(batch.size(), 25u);
    EXPECT_EQ(batch.front().page, offset);
    read += batch.size();
  }
  EXPECT_EQ(read, 100u);
}

TEST_F(StatsQueue, ARangeStopsAtTheEndOfTheQueue) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(30)));
  std::vector<BookOrbitStatEvent> batch;
  ASSERT_TRUE(BookOrbitStatsQueue::readRange(kDir, 25, 25, batch));
  EXPECT_EQ(batch.size(), 5u);
  ASSERT_TRUE(BookOrbitStatsQueue::readRange(kDir, 30, 25, batch));
  EXPECT_TRUE(batch.empty());
}

TEST_F(StatsQueue, AnUnreadableQueueIsNotTrimmedAwayAtTheCap) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(BookOrbitStatsQueue::MAX_QUEUED_EVENTS - 2)));
  const auto before = bytesOf(kQueue);
  cardFaults.readErrorPath = kQueue;
  cardFaults.readErrorAt = recordOffset(100);
  EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(5)));
  EXPECT_EQ(bytesOf(kQueue), before);
}

// An append cut by a power loss leaves part of a record at the end of the queue. The next
// append must not write after it: every later record would straddle two events.
TEST_F(StatsQueue, AnAppendAfterACutOneKeepsRecordsAligned) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(3)));
  cardFaults.writeBudget = 5;  // the next session's first record is cut after 5 bytes
  EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(2, 1'800'000'000)));
  cardFaults = {};
  ASSERT_EQ(bytesOf(kQueue).size(), recordOffset(3) + 5);
  EXPECT_EQ(BookOrbitStatsQueue::queuedCount(kDir), 3u);

  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(2, 1'810'000'000)));
  EXPECT_EQ(bytesOf(kQueue).size(), recordOffset(5));
  std::vector<BookOrbitStatEvent> all;
  ASSERT_TRUE(BookOrbitStatsQueue::readAll(kDir, all));
  ASSERT_EQ(all.size(), 5u);
  const auto first = events(3);
  for (size_t i = 0; i < 3; i++) EXPECT_EQ(std::memcmp(&all[i], &first[i], sizeof(BookOrbitStatEvent)), 0) << i;
  EXPECT_EQ(all[3].startTime, 1'810'000'000u);
  EXPECT_EQ(all[4].startTime, 1'810'000'060u);
  EXPECT_EQ(all[4].durationSeconds, 30u);
}

// At the cap, the oldest go whatever the split between the queue and the new session.
TEST_F(StatsQueue, TheCapDropsTheOldestEvents) {
  constexpr size_t kCap = BookOrbitStatsQueue::MAX_QUEUED_EVENTS;
  for (const size_t queued : {kCap - 1, kCap, size_t{10}}) {
    SCOPED_TRACE(queued);
    Storage.reset();
    ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(queued)));
    const size_t added = queued == 10 ? kCap + 5 : 2;  // a session longer than the cap too
    ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(added, 1'800'000'000)));
    std::vector<BookOrbitStatEvent> all;
    ASSERT_TRUE(BookOrbitStatsQueue::readAll(kDir, all));
    ASSERT_EQ(all.size(), std::min(queued + added, kCap));
    EXPECT_EQ(all.back().startTime, 1'800'000'000u + static_cast<uint32_t>(added - 1) * 60);
    const size_t dropped = queued + added - all.size();
    if (dropped < queued) EXPECT_EQ(all.front().page, dropped);
  }
}

// At the cap the queue is rewritten without its oldest events. A power cut during that
// rewrite, at any point, leaves the previous queue whole: never a cut or empty file.
TEST_F(StatsQueue, ATrimAtTheCapIsAtomic) {
  constexpr size_t kCap = BookOrbitStatsQueue::MAX_QUEUED_EVENTS;
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(kCap)));
  const auto full = bytesOf(kQueue);

  for (const long budget : {0L, 3L, 4L, 1000L, static_cast<long>(full.size()) - 1}) {
    SCOPED_TRACE(budget);
    Storage.files[kQueue] = std::make_shared<std::vector<uint8_t>>(full);
    cardFaults.writeBudget = budget;
    EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(5, 1'800'000'000)));
    cardFaults = {};
    EXPECT_EQ(bytesOf(kQueue), full);
    EXPECT_FALSE(Storage.exists((kQueue + ".tmp").c_str()));
  }

  // Cut after the old queue was moved aside, before the new one was moved in.
  Storage.files.erase(kQueue + ".tmp");
  Storage.files[kQueue] = std::make_shared<std::vector<uint8_t>>(full);
  cardFaults.failRenameFrom = kQueue + ".tmp";
  EXPECT_FALSE(BookOrbitStatsQueue::appendBatch(kDir, events(5, 1'800'000'000)));
  cardFaults = {};
  EXPECT_EQ(bytesOf(kQueue), full);

  // A power cut that left only the .bak: the next read restores it.
  ASSERT_TRUE(Storage.rename(kQueue.c_str(), (kQueue + ".bak").c_str()));
  EXPECT_EQ(BookOrbitStatsQueue::queuedCount(kDir), kCap);
  EXPECT_EQ(bytesOf(kQueue), full);

  // Uncut: the oldest five go, the new five come last.
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(5, 1'800'000'000)));
  std::vector<BookOrbitStatEvent> all;
  ASSERT_TRUE(BookOrbitStatsQueue::readAll(kDir, all));
  ASSERT_EQ(all.size(), kCap);
  EXPECT_EQ(all.front().page, 5);
  EXPECT_EQ(all.back().startTime, 1'800'000'000u + 4 * 60);
  EXPECT_FALSE(Storage.exists((kQueue + ".bak").c_str()));
}

namespace {

class SyncMarker : public ::testing::Test {
 protected:
  void SetUp() override { Storage.reset(); }
};

}  // namespace

TEST_F(SyncMarker, RoundTrips) {
  BookOrbitSyncMarkerFile::write(kDir, 1'790'000'000, {3, 12, 40});
  const auto marker = BookOrbitSyncMarkerFile::read(kDir);
  EXPECT_EQ(marker.timestamp, 1'790'000'000);
  EXPECT_EQ(marker.spineIndex, 3);
  EXPECT_EQ(marker.pageNumber, 12);
  EXPECT_EQ(marker.pageCount, 40);
  EXPECT_FALSE(Storage.exists((kMarker + ".tmp").c_str()));
  EXPECT_FALSE(Storage.exists((kMarker + ".bak").c_str()));
}

// A power cut after every possible number of written bytes, and between the steps of the
// swap: the next read finds the previous marker or the new one, never a book without history.
TEST_F(SyncMarker, ACutSaveKeepsThePreviousMarker) {
  for (long budget = 0; budget < static_cast<long>(BookOrbitSmartSync::MARKER_SIZE); budget++) {
    Storage.reset();
    BookOrbitSyncMarkerFile::write(kDir, 1'790'000'000, {3, 12, 40});
    cardFaults.writeBudget = budget;
    BookOrbitSyncMarkerFile::write(kDir, 1'790'000'600, {4, 2, 40});
    cardFaults = {};
    const auto marker = BookOrbitSyncMarkerFile::read(kDir);
    SCOPED_TRACE(budget);
    EXPECT_EQ(marker.timestamp, 1'790'000'000);
    EXPECT_EQ(marker.spineIndex, 3);
    EXPECT_EQ(marker.pageNumber, 12);
  }

  // Cut between moving the old marker aside and moving the new one in.
  Storage.reset();
  BookOrbitSyncMarkerFile::write(kDir, 1'790'000'000, {3, 12, 40});
  cardFaults.failRenameFrom = kMarker + ".tmp";
  BookOrbitSyncMarkerFile::write(kDir, 1'790'000'600, {4, 2, 40});
  const auto kept = BookOrbitSyncMarkerFile::read(kDir);
  EXPECT_EQ(kept.timestamp, 1'790'000'000);
  EXPECT_EQ(kept.spineIndex, 3);

  // A power cut that leaves only the .bak (old marker moved aside, nothing moved in yet).
  Storage.reset();
  BookOrbitSyncMarkerFile::write(kDir, 1'790'000'000, {3, 12, 40});
  ASSERT_TRUE(Storage.rename(kMarker.c_str(), (kMarker + ".bak").c_str()));
  const auto restored = BookOrbitSyncMarkerFile::read(kDir);
  EXPECT_EQ(restored.timestamp, 1'790'000'000);
  EXPECT_TRUE(Storage.exists(kMarker.c_str()));
}

namespace {

class StatsUpload : public ::testing::Test, public BookOrbitSyncReporter {
 protected:
  void SetUp() override {
    Storage.reset();
    BookOrbitSyncClient::reset();
  }
  void beginPhase(const char*, size_t) override {}
  void reportProgress(size_t, size_t) override {}
  void endPhase() override {}
  bool wakeRequested() const override { return false; }
  size_t upload() { return BookOrbitStatsUpload::uploadQueued("/books/a.epub", "hash", *this); }
};

}  // namespace

TEST_F(StatsUpload, AllAcceptedClearsTheQueue) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(100)));
  EXPECT_EQ(upload(), 100u);
  EXPECT_EQ(BookOrbitSyncClient::received.size(), 100u);
  EXPECT_FALSE(Storage.exists(kQueue.c_str()));
}

// 100 events, the card failing inside the second batch: nothing more is sent and nothing
// is cleared, then the next sync sends all of them.
TEST_F(StatsUpload, AReadErrorStopsTheUploadWithoutClearing) {
  ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(100)));
  const auto before = bytesOf(kQueue);
  cardFaults.readErrorPath = kQueue;
  cardFaults.readErrorAt = recordOffset(35);
  EXPECT_EQ(upload(), 25u);
  EXPECT_EQ(BookOrbitSyncClient::calls, 1u);
  EXPECT_EQ(bytesOf(kQueue), before);

  cardFaults = {};
  BookOrbitSyncClient::received.clear();
  EXPECT_EQ(upload(), 100u);
  ASSERT_EQ(BookOrbitSyncClient::received.size(), 100u);
  for (size_t i = 0; i < 100; i++) EXPECT_EQ(BookOrbitSyncClient::received[i].page, i);
  EXPECT_FALSE(Storage.exists(kQueue.c_str()));
}

// A first batch accepted, then 404 (a proxy, a server being updated): the queue stays,
// and is sent once the endpoint answers again.
TEST_F(StatsUpload, AMissingEndpointKeepsTheQueue) {
  for (const int code : {404, 405, 501}) {
    SCOPED_TRACE(code);
    Storage.reset();
    BookOrbitSyncClient::reset();
    ASSERT_TRUE(BookOrbitStatsQueue::appendBatch(kDir, events(60)));
    BookOrbitSyncClient::script = {{BookOrbitSyncClient::OK, 200}, {BookOrbitSyncClient::SERVER_ERROR, code}};
    EXPECT_EQ(upload(), 25u);
    EXPECT_EQ(BookOrbitStatsQueue::queuedCount(kDir), 60u);
    EXPECT_EQ(upload(), 60u);
    EXPECT_FALSE(Storage.exists(kQueue.c_str()));
  }
}
