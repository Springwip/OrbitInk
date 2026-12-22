#pragma once

#include <cstdint>
#include <string_view>

#include "BookOrbitSmartSync.h"

// The rules of the library sync (BookOrbitLibrarySync): which books a pass looks at and what
// it may do with their reading position without an open book, a screen or a person. Free of
// storage and network code so they can be tested on their own (test/bookorbit_library_sync).
//
// A position read on this device and left behind (another book opened, no sync since) is
// sent only when nothing can be lost by it: the server has nothing for the book, or what it
// holds is still what this device left there. Anything else needs the book open: the server
// position mapped into local pages, the reset rules and, when the two sides disagree, the
// choice screen. The book's own sync (from the reader, at sleep, or when it is opened) does
// that; the library sync leaves the book to it.
namespace BookOrbitLibraryRules {

// Books whose position a pass prepares, which costs one EPUB load each before Wi-Fi.
constexpr size_t MAX_PROGRESS_BOOKS = 8;
// Books whose queued reading sessions a pass sends. Each costs a request per 25 events.
constexpr size_t MAX_STATS_BOOKS = 64;

// Whether the saved local position is somewhere else than where the last sync of the book
// left both sides. No recorded position counts as moved: there is nothing to compare with.
// The marker's page is rescaled to today's page count, as the smart sync does.
constexpr bool movedSinceSync(const BookOrbitSmartSync::Position& local, const BookOrbitSmartSync::Marker& marker) {
  if (!marker.hasPosition()) return true;
  const BookOrbitSmartSync::Position recorded = marker.position();
  const BookOrbitSmartSync::Position scaled{recorded.spineIndex,
                                            BookOrbitSmartSync::pageOutOf(recorded, local.pageCount), local.pageCount};
  return !BookOrbitSmartSync::samePlace(local, scaled);
}

enum class ProgressStep : uint8_t {
  Upload,  // nothing on the server can be lost: send this device's position
  Leave,   // the server moved, or cannot be compared: the book's own sync decides
};

// What the server answered for the book.
struct Remote {
  bool found = false;         // false: the server holds no position for the book
  int64_t timestamp = 0;      // the server's date of its position
  std::string_view deviceId;  // who sent it
  std::string_view progress;  // its XPointer
  float percentage = 0.0f;
};

// ownDeviceId: BookOrbitSyncClient::deviceId(). resetPending: a "Reset reading" made on
// this device waits for the book's sync (ReadingResetFile). finishedAt: when the book was
// marked finished here and BookOrbit has not been told yet (BookOrbitBookStates), 0 otherwise.
constexpr ProgressStep decide(const Remote& remote, const BookOrbitSmartSync::Marker& marker,
                              const std::string_view ownDeviceId, const bool resetPending,
                              const int64_t finishedAt = 0) {
  // A reset is settled with the book's own position rules (ReadingReset::decide).
  if (resetPending) return ProgressStep::Leave;
  if (!remote.found) return ProgressStep::Upload;
  // A reset made in BookOrbit: the start of the book has to be applied and confirmed first.
  if (BookOrbitSmartSync::isServerReset(remote.deviceId, remote.progress, remote.percentage)) {
    return ProgressStep::Leave;
  }
  // A book finished here after the server's position was sent: finished is the book's end, the
  // later word on it, whichever reader sent that position (maintainer, 22/12).
  if (finishedAt > 0 && remote.timestamp > 0 && remote.timestamp < finishedAt) return ProgressStep::Upload;
  // The last position the server took is this device's own: nobody read elsewhere since.
  if (!ownDeviceId.empty() && remote.deviceId == ownDeviceId) return ProgressStep::Upload;
  // The server still holds what the last sync of the book saw there.
  if (marker.timestamp > 0 && remote.timestamp == marker.timestamp) return ProgressStep::Upload;
  return ProgressStep::Leave;
}

}  // namespace BookOrbitLibraryRules
