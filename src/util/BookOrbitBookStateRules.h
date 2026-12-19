#pragma once

#include <cstdint>
#include <string_view>

// A book's reading status (reading, finished, abandoned) and its rating, as this reader and
// BookOrbit each hold them, and how a sync settles the two. Free of storage and network code
// so the rules can be tested on their own (test/bookorbit_book_states); BookOrbitBookStates
// keeps the records and BookOrbitLibrarySync talks to the server.
//
// Each side is compared with what both agreed on at the last sync of the book. A side that
// moved since wins; when both moved, the more recent change wins, to the second (BookOrbit's
// statusUpdatedAt against the time this reader recorded its own change). A change this reader
// cannot date (made before it kept these records) gives way to the server's.
namespace BookOrbitBookStateRules {

enum class Status : uint8_t {
  Reading = 0,    // to read or reading: BookOrbit's unread, want to read, reading, rereading
  Complete = 1,   // finished: read, skimmed
  Abandoned = 2,  // abandoned, on hold
};

// What BookOrbit's book-states route answers for a status it holds.
constexpr Status fromDeviceStatus(const std::string_view status) {
  if (status == "complete") return Status::Complete;
  if (status == "abandoned") return Status::Abandoned;
  return Status::Reading;
}

// What the catalog's read-status route takes.
constexpr const char* toReadStatus(const Status status) {
  switch (status) {
    case Status::Complete:
      return "read";
    case Status::Abandoned:
      return "abandoned";
    case Status::Reading:
      return "reading";
  }
  return "reading";
}

// One side's value, with when it was set (epoch seconds, 0 = unknown).
struct Side {
  Status status = Status::Reading;
  int64_t statusAt = 0;
  uint8_t rating = 0;  // 1-5, 0 = none
  int64_t ratingAt = 0;
};

// What BookOrbit answered. statusSet/ratingSet false: it holds none (a book never touched).
struct Server {
  Side value;
  bool statusSet = false;
  bool ratingSet = false;
};

// What both sides held at the last settled sync of the book.
struct Agreed {
  bool known = false;  // false: never synced (the first sync of a book)
  Status status = Status::Reading;
  uint8_t rating = 0;
};

enum class Action : uint8_t {
  Nothing,        // both sides agree, or only the record needs refreshing
  PushToServer,   // this reader's value is the one to keep
  ApplyToDevice,  // BookOrbit's value is the one to keep
};

namespace detail {
constexpr Action newer(const int64_t deviceAt, const int64_t serverAt) {
  if (deviceAt <= 0) return Action::ApplyToDevice;
  return deviceAt > serverAt ? Action::PushToServer : Action::ApplyToDevice;
}
}  // namespace detail

constexpr Action decideStatus(const Side& device, const Server& server, const Agreed& agreed) {
  const Status serverStatus = server.statusSet ? server.value.status : Status::Reading;
  if (device.status == serverStatus) return Action::Nothing;
  if (!agreed.known) {
    // First sync of the book. BookOrbit sets "reading" on its own as soon as a book is read
    // anywhere; finished and abandoned are always somebody's decision.
    if (!server.statusSet || serverStatus == Status::Reading) return Action::PushToServer;
    if (device.status == Status::Reading) return Action::ApplyToDevice;
    return detail::newer(device.statusAt, server.value.statusAt);
  }
  const bool deviceMoved = device.status != agreed.status;
  const bool serverMoved = serverStatus != agreed.status;
  if (deviceMoved && !serverMoved) return Action::PushToServer;
  if (!deviceMoved) return Action::ApplyToDevice;
  return detail::newer(device.statusAt, server.value.statusAt);
}

constexpr Action decideRating(const Side& device, const Server& server, const Agreed& agreed) {
  const uint8_t serverRating = server.ratingSet ? server.value.rating : 0;
  if (device.rating == serverRating) return Action::Nothing;
  if (!agreed.known) {
    if (serverRating == 0) return Action::PushToServer;
    if (device.rating == 0) return Action::ApplyToDevice;
    return detail::newer(device.ratingAt, server.value.ratingAt);
  }
  const bool deviceMoved = device.rating != agreed.rating;
  const bool serverMoved = serverRating != agreed.rating;
  if (deviceMoved && !serverMoved) return Action::PushToServer;
  if (!deviceMoved) return Action::ApplyToDevice;
  return detail::newer(device.ratingAt, server.value.ratingAt);
}

// ISO 8601 UTC as BookOrbit sends its dates ("2026-12-19T10:42:07.123Z") to epoch seconds;
// 0 when it is not one.
constexpr int64_t parseIsoUtc(const std::string_view text) {
  if (text.size() < 19 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':') {
    return 0;
  }
  int64_t parts[6] = {};
  constexpr int offsets[6] = {0, 5, 8, 11, 14, 17};
  constexpr int lengths[6] = {4, 2, 2, 2, 2, 2};
  for (int p = 0; p < 6; p++) {
    for (int i = 0; i < lengths[p]; i++) {
      const char c = text[offsets[p] + i];
      if (c < '0' || c > '9') return 0;
      parts[p] = parts[p] * 10 + (c - '0');
    }
  }
  if (parts[1] < 1 || parts[1] > 12 || parts[2] < 1 || parts[2] > 31 || parts[3] > 23 || parts[4] > 59 ||
      parts[5] > 60) {
    return 0;
  }
  // Days from civil (proleptic Gregorian), H. Hinnant's algorithm.
  const int64_t y = parts[0] - (parts[1] <= 2 ? 1 : 0);
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t m = parts[1];
  const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + parts[2] - 1;
  const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const int64_t days = era * 146097 + doe - 719468;
  return days * 86400 + parts[3] * 3600 + parts[4] * 60 + parts[5];
}

}  // namespace BookOrbitBookStateRules
