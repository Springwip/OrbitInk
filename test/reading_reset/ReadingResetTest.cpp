// Covers the "reset reading" record and what the next BookOrbit sync of the book does with it.

#include <gtest/gtest.h>

#include <cstdint>

#include "ReadingReset.h"

namespace {

using ReadingReset::Decision;
using ReadingReset::Pending;

constexpr int64_t kReset = 1'797'000'000;  // December 2026

Pending pendingAt(const int64_t time) {
  Pending pending;
  pending.present = true;
  pending.resetTime = time;
  return pending;
}

}  // namespace

TEST(ReadingReset, RecordRoundTrips) {
  uint8_t raw[ReadingReset::RECORD_SIZE];
  ReadingReset::encode(kReset, raw);
  const Pending pending = ReadingReset::decode(raw, sizeof(raw));
  EXPECT_TRUE(pending.present);
  EXPECT_EQ(pending.resetTime, kReset);
}

TEST(ReadingReset, UnknownClockIsKeptAsZero) {
  uint8_t raw[ReadingReset::RECORD_SIZE];
  ReadingReset::encode(-5, raw);
  const Pending pending = ReadingReset::decode(raw, sizeof(raw));
  EXPECT_TRUE(pending.present);
  EXPECT_EQ(pending.resetTime, 0);
}

TEST(ReadingReset, TornOrForeignRecordsAreNoReset) {
  uint8_t raw[ReadingReset::RECORD_SIZE];
  ReadingReset::encode(kReset, raw);
  EXPECT_FALSE(ReadingReset::decode(raw, sizeof(raw) - 1).present);
  EXPECT_FALSE(ReadingReset::decode(nullptr, sizeof(raw)).present);
  raw[0] ^= 0xFF;
  EXPECT_FALSE(ReadingReset::decode(raw, sizeof(raw)).present);
}

TEST(ReadingReset, NoRecordLeavesTheUsualRules) {
  EXPECT_EQ(ReadingReset::decide(Pending{}, kReset + 60, false), Decision::NoReset);
}

// The case the maintainer hit: the server still holds the position from before the reset.
TEST(ReadingReset, ServerPositionFromBeforeTheResetIsReplaced) {
  EXPECT_EQ(ReadingReset::decide(pendingAt(kReset), kReset - 3600, false), Decision::UploadLocal);
  EXPECT_EQ(ReadingReset::decide(pendingAt(kReset), kReset, false), Decision::UploadLocal);
}

TEST(ReadingReset, ReadingElsewhereAfterTheResetIsNotThrownAway) {
  EXPECT_EQ(ReadingReset::decide(pendingAt(kReset), kReset + 60, false), Decision::FollowServer);
}

// BookOrbit's web reader and a server-side reset date the start of the book "now".
TEST(ReadingReset, ALaterStartOfTheBookIsStillReplaced) {
  EXPECT_EQ(ReadingReset::decide(pendingAt(kReset), kReset + 60, true), Decision::UploadLocal);
}

TEST(ReadingReset, WithoutATrustedResetTimeTheResetWins) {
  EXPECT_EQ(ReadingReset::decide(pendingAt(0), kReset + 3600, false), Decision::UploadLocal);
}

TEST(ReadingReset, StartOfTheBook) {
  EXPECT_TRUE(ReadingReset::atStart(0, 0));
  EXPECT_TRUE(ReadingReset::atStart(0, 1));
  EXPECT_FALSE(ReadingReset::atStart(0, 2));
  EXPECT_FALSE(ReadingReset::atStart(1, 0));
}

// A progress reset made in BookOrbit (served as the start of the book under "bookorbit-web",
// dated now) must not turn a local reset into a conflict: BookOrbitSyncActivity checks the
// pending local reset before BookOrbitSmartSync::decide(..., serverReset) and passes a served
// reset as the start of the book, wherever it maps to.
TEST(ReadingReset, AServerResetAfterALocalResetStillUploads) {
  constexpr bool kServerReset = true;
  EXPECT_EQ(ReadingReset::decide(pendingAt(kReset), kReset + 3600, kServerReset || ReadingReset::atStart(3, 7)),
            Decision::UploadLocal);
}

// --- Earlier reads (ReadHistory.h) ---

#include "ReadHistory.h"

namespace {
ReadHistory::PastRead pastRead(const uint8_t day, const uint32_t seconds) {
  ReadHistory::PastRead read;
  read.started = {2026, 11, day};
  read.finished = {2026, 12, day};
  read.readingSeconds = seconds;
  read.sessions = 3;
  read.pagesTurned = 120;
  return read;
}
}  // namespace

TEST(ReadHistory, AFirstReadHasNoHistory) {
  ReadHistory::History history;
  EXPECT_EQ(history.currentReadNumber(), 1);
  EXPECT_FALSE(ReadHistory::decode(nullptr, 0, history));
  EXPECT_EQ(history.currentReadNumber(), 1);
}

TEST(ReadHistory, ArchivedReadsRoundTrip) {
  ReadHistory::History history;
  history.append(pastRead(1, 3600));
  history.append(pastRead(2, 7200));
  EXPECT_EQ(history.currentReadNumber(), 3);
  uint8_t raw[ReadHistory::MAX_SIZE];
  const size_t size = ReadHistory::encode(history, raw);
  EXPECT_EQ(size, ReadHistory::HEADER_SIZE + 2 * ReadHistory::ENTRY_SIZE);
  ReadHistory::History back;
  ASSERT_TRUE(ReadHistory::decode(raw, size, back));
  EXPECT_EQ(back.finishedReads, 2);
  ASSERT_EQ(back.count, 2);
  EXPECT_EQ(back.reads[1].readingSeconds, 7200U);
  EXPECT_EQ(back.reads[1].started.day, 2);
  EXPECT_EQ(back.reads[0].finished.month, 12);
  EXPECT_EQ(back.reads[0].sessions, 3);
  EXPECT_EQ(back.reads[0].pagesTurned, 120U);
}

// Archived, then the statistics of the new read could not be saved: the next try archives it again.
TEST(ReadHistory, ARetryDoesNotArchiveTheSameReadTwice) {
  ReadHistory::History history;
  history.append(pastRead(1, 3600));
  history.append(pastRead(1, 3600));
  EXPECT_EQ(history.count, 1);
  EXPECT_EQ(history.currentReadNumber(), 2);
  history.append(pastRead(1, 3601));
  EXPECT_EQ(history.currentReadNumber(), 3);
}

TEST(ReadHistory, TheOldestReadGoesButTheCountStays) {
  ReadHistory::History history;
  for (uint8_t i = 0; i < ReadHistory::MAX_READS + 2; ++i) history.append(pastRead(i + 1, i));
  EXPECT_EQ(history.count, ReadHistory::MAX_READS);
  EXPECT_EQ(history.finishedReads, ReadHistory::MAX_READS + 2);
  EXPECT_EQ(history.reads[0].readingSeconds, 2U);
  uint8_t raw[ReadHistory::MAX_SIZE];
  ReadHistory::History back;
  ASSERT_TRUE(ReadHistory::decode(raw, ReadHistory::encode(history, raw), back));
  EXPECT_EQ(back.currentReadNumber(), ReadHistory::MAX_READS + 3);
}

TEST(ReadHistory, TornOrForeignRecordsAreAFirstRead) {
  ReadHistory::History history;
  history.append(pastRead(1, 60));
  uint8_t raw[ReadHistory::MAX_SIZE];
  const size_t size = ReadHistory::encode(history, raw);
  ReadHistory::History back;
  EXPECT_FALSE(ReadHistory::decode(raw, size - 1, back));
  EXPECT_EQ(back.currentReadNumber(), 1);
  raw[4] = ReadHistory::VERSION + 1;
  EXPECT_FALSE(ReadHistory::decode(raw, size, back));
}
