// Covers what the library sync may do with a book's position while the book is closed:
// which books it looks at, and when it sends the position or leaves it to the book's sync.

#include <gtest/gtest.h>

#include <cstdint>

#include "BookOrbitLibraryRules.h"

namespace {

using BookOrbitLibraryRules::decide;
using BookOrbitLibraryRules::movedSinceSync;
using BookOrbitLibraryRules::ProgressStep;
using BookOrbitLibraryRules::Remote;
using BookOrbitSmartSync::makeMarker;
using BookOrbitSmartSync::Marker;

constexpr int64_t kLastSync = 1'790'000'000;
constexpr const char* kSelf = "crossink-a1b2c3d4e5f6";

Remote serverAt(const int64_t timestamp, const char* deviceId = "boox-1",
                const char* progress = "/body/DocFragment[7]/body/p[3]", const float percentage = 0.4f) {
  Remote remote;
  remote.found = true;
  remote.timestamp = timestamp;
  remote.deviceId = deviceId;
  remote.progress = progress;
  remote.percentage = percentage;
  return remote;
}

}  // namespace

TEST(BookOrbitLibrarySync, PositionWithinAPageOfTheLastSyncHasNotMoved) {
  const Marker marker = makeMarker(kLastSync, {5, 12, 30});
  EXPECT_FALSE(movedSinceSync({5, 12, 30}, marker));
  EXPECT_FALSE(movedSinceSync({5, 13, 30}, marker));
  EXPECT_TRUE(movedSinceSync({5, 14, 30}, marker));
  EXPECT_TRUE(movedSinceSync({6, 0, 20}, marker));
}

TEST(BookOrbitLibrarySync, MarkerPageIsRescaledToTodaysLayout) {
  // Page 12 of 30 is page 24 of 60 after a smaller font: the same place.
  const Marker marker = makeMarker(kLastSync, {5, 12, 30});
  EXPECT_FALSE(movedSinceSync({5, 24, 59}, marker));
  EXPECT_TRUE(movedSinceSync({5, 30, 60}, marker));
}

TEST(BookOrbitLibrarySync, NoRecordedPositionCountsAsMoved) {
  Marker datedOnly;
  datedOnly.timestamp = kLastSync;
  EXPECT_TRUE(movedSinceSync({0, 0, 1}, datedOnly));
  EXPECT_TRUE(movedSinceSync({0, 0, 1}, Marker{}));
}

TEST(BookOrbitLibrarySync, UploadsWhenTheServerHasNothing) {
  EXPECT_EQ(decide(Remote{}, Marker{}, kSelf, false), ProgressStep::Upload);
  EXPECT_EQ(decide(Remote{}, makeMarker(kLastSync, {1, 1, 10}), kSelf, false), ProgressStep::Upload);
}

TEST(BookOrbitLibrarySync, UploadsWhenTheServerStillHoldsWhatTheLastSyncLeft) {
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync), marker, kSelf, false), ProgressStep::Upload);
}

TEST(BookOrbitLibrarySync, UploadsOverItsOwnLastPosition) {
  // The marker's date can differ from the server's (a clock ahead, an older release that
  // recorded its own push time): the server's position is still this reader's own.
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync + 3600, kSelf), marker, kSelf, false), ProgressStep::Upload);
  EXPECT_EQ(decide(serverAt(kLastSync + 3600, kSelf), Marker{}, kSelf, false), ProgressStep::Upload);
}

TEST(BookOrbitLibrarySync, LeavesABookReadElsewhereSinceTheLastSync) {
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync + 60), marker, kSelf, false), ProgressStep::Leave);
  // An older server date is not this device's last sync either: compare nothing, leave it.
  EXPECT_EQ(decide(serverAt(kLastSync - 60), marker, kSelf, false), ProgressStep::Leave);
}

TEST(BookOrbitLibrarySync, LeavesABookWithoutSyncHistoryThatTheServerKnows) {
  EXPECT_EQ(decide(serverAt(kLastSync), Marker{}, kSelf, false), ProgressStep::Leave);
}

TEST(BookOrbitLibrarySync, LeavesAProgressResetMadeInBookOrbit) {
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  const Remote reset = serverAt(kLastSync, "bookorbit-web", "/body/DocFragment[1]/body", 0.0f);
  EXPECT_EQ(decide(reset, marker, kSelf, false), ProgressStep::Leave);
}

TEST(BookOrbitLibrarySync, LeavesAResetMadeOnThisReader) {
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync), marker, kSelf, true), ProgressStep::Leave);
  EXPECT_EQ(decide(Remote{}, marker, kSelf, true), ProgressStep::Leave);
}

TEST(BookOrbitLibrarySync, SendsTheEndOfABookFinishedHereAfterTheServerPosition) {
  // Marked finished here (from its sheet, never synced) after another reader's position: the
  // book's end goes to BookOrbit (maintainer, 22/12: a finished book counts as 100 %).
  EXPECT_EQ(decide(serverAt(kLastSync), Marker{}, kSelf, false, kLastSync + 60), ProgressStep::Upload);
  const Marker marker = makeMarker(kLastSync - 600, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync), marker, kSelf, false, kLastSync + 60), ProgressStep::Upload);
}

TEST(BookOrbitLibrarySync, LeavesAPositionSentAfterTheBookWasFinishedHere) {
  // Another reader moved the book after it was finished here (a second read there): its
  // position stays. A reset waiting, or one made in BookOrbit, are still settled first.
  EXPECT_EQ(decide(serverAt(kLastSync + 60), Marker{}, kSelf, false, kLastSync), ProgressStep::Leave);
  EXPECT_EQ(decide(serverAt(kLastSync), Marker{}, kSelf, true, kLastSync + 60), ProgressStep::Leave);
  const Remote reset = serverAt(kLastSync, "bookorbit-web", "/body/DocFragment[1]/body", 0.0f);
  EXPECT_EQ(decide(reset, Marker{}, kSelf, false, kLastSync + 60), ProgressStep::Leave);
  // An unknown finish date changes nothing.
  EXPECT_EQ(decide(serverAt(kLastSync), Marker{}, kSelf, false, 0), ProgressStep::Leave);
}

TEST(BookOrbitLibrarySync, AnUnknownOwnIdNeverMatchesAnEmptyServerId) {
  const Marker marker = makeMarker(kLastSync, {3, 2, 10});
  EXPECT_EQ(decide(serverAt(kLastSync + 60, ""), marker, "", false), ProgressStep::Leave);
}
