#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

/**
 * The library sync: what BookOrbit has to hear about the books on this reader that are not
 * the open one. A book's own sync (BookOrbitSyncActivity) covers only that book, so a book
 * read and then left for another kept its reading sessions queued and its position unsent
 * until it was opened and synced again.
 *
 * A pass covers:
 * - the reading sessions queued for any book (its content-keyed state folder holds the
 *   queue), sent as the book's own sync sends them;
 * - the position of the recent books read since their last sync, sent only when the server
 *   still holds what that sync left there (BookOrbitLibraryRules). Any other case needs the
 *   book open and is left to its own sync.
 *
 * - the status (reading, finished, abandoned) and rating of the BookOrbit books, both ways
 *   (BookOrbitStatusSync).
 *
 * Both halves are bounded (BookOrbitLibraryRules::MAX_*): the rest waits for the next pass.
 * Runs from the BookOrbit syncs that need no open book: the sleep sync, after the open
 * book's own sync, and the BookOrbit page's Sync. prepare() runs before Wi-Fi (it loads each
 * book whose position it maps), run() with Wi-Fi up. Both poll `cancelled` between books.
 */
namespace BookOrbitLibrarySync {

enum class Step : uint8_t {
  Preparing,  // prepare(): `done` of `total` recent books looked at
  Sending,    // run(): `done` of `total` books sent
};

// Called once per book: the receiver decides when to repaint.
struct Progress {
  void* context = nullptr;
  void (*report)(void* context, Step step, size_t done, size_t total) = nullptr;
};

// What run() did, for a screen and the log.
struct Summary {
  size_t statsBooks = 0;     // books whose queued reading sessions went out
  size_t statsEvents = 0;    // reading-session events the server accepted
  size_t positionsSent = 0;  // positions sent and confirmed
  size_t positionsLeft = 0;  // positions left to the book's own sync (the server moved)
  size_t statesChanged = 0;  // books whose status or rating was settled one way or the other
  bool failed = false;       // the server could not be reached or refused this reader
};

// Offline half. skipPath: a book whose own sync runs in the same boot (the sleep sync's open
// book), or empty.
void prepare(bool (*cancelled)(), const Progress* progress = nullptr, const std::string& skipPath = {});

// Online half: sends what prepare() found, then forgets it.
Summary run(bool (*cancelled)(), const Progress* progress = nullptr);

}  // namespace BookOrbitLibrarySync
