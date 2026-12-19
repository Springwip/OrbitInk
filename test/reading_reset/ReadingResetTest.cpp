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

// The case Joel hit: the server still holds the position from before the reset.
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
