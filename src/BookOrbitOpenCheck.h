#pragma once

#include <string>

/**
 * "Sync When Opening a Book" (BookOrbit settings, off by default): a book opened from a list
 * is synced with BookOrbit before the reader shows it, so it opens where it was last read on
 * any reader. It starts the BookOrbit sync, in place or through its network boot, with the
 * BOOKORBIT_SYNC_PAYLOAD_OPEN_CHECK payload; that sync joins a saved network on its own,
 * follows the Smart sync rules, and opens the book whatever happens (no network, no server):
 * only a choice a person must make (a conflict, a first sync) is shown.
 *
 * Only for an EPUB BookOrbit knows (a catalog download, or a book synced before) with an
 * account and a saved network: anything else opens at once.
 */
namespace BookOrbitOpenCheck {

// Starts the check for a book being opened; false when it does not apply (open it as usual).
bool start(const std::string& bookPath);

}  // namespace BookOrbitOpenCheck
