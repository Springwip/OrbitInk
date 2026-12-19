#include <gtest/gtest.h>

#include "BookOrbitBookStateRules.h"

using namespace BookOrbitBookStateRules;

namespace {

constexpr int64_t kMorning = 1766131200;  // 2025-12-19T08:00:00Z
constexpr int64_t kEvening = kMorning + 10 * 3600;

Side device(const Status status, const int64_t statusAt = 0, const uint8_t rating = 0, const int64_t ratingAt = 0) {
  return Side{status, statusAt, rating, ratingAt};
}

Server server(const Status status, const int64_t statusAt, const uint8_t rating = 0, const int64_t ratingAt = 0) {
  Server out;
  out.value = Side{status, statusAt, rating, ratingAt};
  out.statusSet = true;
  out.ratingSet = rating != 0;
  return out;
}

Server untouched() { return Server{}; }

Agreed agreed(const Status status, const uint8_t rating = 0) { return Agreed{true, status, rating}; }

}  // namespace

TEST(BookOrbitBookStates, MapsBookOrbitsNamesBothWays) {
  EXPECT_EQ(fromDeviceStatus("complete"), Status::Complete);
  EXPECT_EQ(fromDeviceStatus("abandoned"), Status::Abandoned);
  EXPECT_EQ(fromDeviceStatus("reading"), Status::Reading);
  EXPECT_EQ(fromDeviceStatus(""), Status::Reading);
  EXPECT_STREQ(toReadStatus(Status::Complete), "read");
  EXPECT_STREQ(toReadStatus(Status::Abandoned), "abandoned");
  EXPECT_STREQ(toReadStatus(Status::Reading), "reading");
}

TEST(BookOrbitBookStates, ParsesBookOrbitDates) {
  EXPECT_EQ(parseIsoUtc("2025-12-19T08:00:00.000Z"), kMorning);
  EXPECT_EQ(parseIsoUtc("2025-12-19T08:00:00Z"), kMorning);
  EXPECT_EQ(parseIsoUtc("1970-01-01T00:00:00Z"), 0);
  EXPECT_EQ(parseIsoUtc("2024-02-29T23:59:59Z"), 1709251199);
  EXPECT_EQ(parseIsoUtc(""), 0);
  EXPECT_EQ(parseIsoUtc("2025-12-19"), 0);
  EXPECT_EQ(parseIsoUtc("2025-13-19T08:00:00Z"), 0);
  EXPECT_EQ(parseIsoUtc("2025-12-19 08:00:00"), 0);
}

// The maintainer's case: a book marked read in BookOrbit is marked finished on the reader.
TEST(BookOrbitBookStates, ABookReadInBookOrbitIsFinishedHere) {
  // First sync of the book.
  EXPECT_EQ(decideStatus(device(Status::Reading), server(Status::Complete, kMorning), Agreed{}), Action::ApplyToDevice);
  // Synced before as being read.
  EXPECT_EQ(decideStatus(device(Status::Reading), server(Status::Complete, kMorning), agreed(Status::Reading)),
            Action::ApplyToDevice);
  EXPECT_EQ(decideStatus(device(Status::Reading), server(Status::Abandoned, kMorning), agreed(Status::Reading)),
            Action::ApplyToDevice);
}

TEST(BookOrbitBookStates, ABookFinishedHereIsMarkedReadInBookOrbit) {
  // BookOrbit set "reading" on its own when the book was opened; finishing it here wins.
  EXPECT_EQ(decideStatus(device(Status::Complete, kEvening), server(Status::Reading, kMorning), Agreed{}),
            Action::PushToServer);
  EXPECT_EQ(decideStatus(device(Status::Complete), untouched(), Agreed{}), Action::PushToServer);
  EXPECT_EQ(
      decideStatus(device(Status::Complete, kEvening), server(Status::Reading, kMorning), agreed(Status::Reading)),
      Action::PushToServer);
  // Finished the same day BookOrbit last moved it: the order of the two is known to the second.
  EXPECT_EQ(decideStatus(device(Status::Abandoned, kMorning + 60), server(Status::Reading, kMorning),
                         agreed(Status::Reading)),
            Action::PushToServer);
}

TEST(BookOrbitBookStates, ReadingAgainHereStartsAgainInBookOrbit) {
  // "Reset reading" on a finished book: the reader is reading it again.
  EXPECT_EQ(
      decideStatus(device(Status::Reading, kEvening), server(Status::Complete, kMorning), agreed(Status::Complete)),
      Action::PushToServer);
  // BookOrbit started a reread: the reader follows.
  EXPECT_EQ(
      decideStatus(device(Status::Complete, kMorning), server(Status::Reading, kEvening), agreed(Status::Complete)),
      Action::ApplyToDevice);
}

TEST(BookOrbitBookStates, BothSidesMovedTheNewerChangeWins) {
  const Agreed reading = agreed(Status::Reading);
  EXPECT_EQ(decideStatus(device(Status::Abandoned, kEvening), server(Status::Complete, kMorning), reading),
            Action::PushToServer);
  EXPECT_EQ(decideStatus(device(Status::Abandoned, kMorning), server(Status::Complete, kEvening), reading),
            Action::ApplyToDevice);
  // A change this reader cannot date gives way.
  EXPECT_EQ(decideStatus(device(Status::Abandoned, 0), server(Status::Complete, kMorning), reading),
            Action::ApplyToDevice);
  // First sync, both set and different: the same rule.
  EXPECT_EQ(decideStatus(device(Status::Abandoned, kEvening), server(Status::Complete, kMorning), Agreed{}),
            Action::PushToServer);
  EXPECT_EQ(decideStatus(device(Status::Abandoned, 0), server(Status::Complete, kMorning), Agreed{}),
            Action::ApplyToDevice);
}

TEST(BookOrbitBookStates, NothingToDoWhenBothAgree) {
  EXPECT_EQ(decideStatus(device(Status::Reading), untouched(), Agreed{}), Action::Nothing);
  EXPECT_EQ(decideStatus(device(Status::Reading), server(Status::Reading, kMorning), Agreed{}), Action::Nothing);
  EXPECT_EQ(
      decideStatus(device(Status::Complete, kMorning), server(Status::Complete, kEvening), agreed(Status::Reading)),
      Action::Nothing);
}

TEST(BookOrbitBookStates, RatingsFollowTheSameRules) {
  // Rated in BookOrbit only.
  EXPECT_EQ(decideRating(device(Status::Reading), server(Status::Reading, 0, 4, kMorning), Agreed{}),
            Action::ApplyToDevice);
  // Rated here only.
  EXPECT_EQ(decideRating(device(Status::Reading, 0, 5, kMorning), untouched(), Agreed{}), Action::PushToServer);
  // Rating cleared here since the last sync.
  EXPECT_EQ(decideRating(device(Status::Reading, 0, 0, kEvening), server(Status::Reading, 0, 3, kMorning),
                         agreed(Status::Reading, 3)),
            Action::PushToServer);
  // Changed on both sides.
  EXPECT_EQ(decideRating(device(Status::Reading, 0, 2, kEvening), server(Status::Reading, 0, 4, kMorning),
                         agreed(Status::Reading, 3)),
            Action::PushToServer);
  EXPECT_EQ(decideRating(device(Status::Reading, 0, 2, kMorning), server(Status::Reading, 0, 4, kEvening),
                         agreed(Status::Reading, 3)),
            Action::ApplyToDevice);
  EXPECT_EQ(decideRating(device(Status::Reading, 0, 4), server(Status::Reading, 0, 4, kMorning), Agreed{}),
            Action::Nothing);
}
