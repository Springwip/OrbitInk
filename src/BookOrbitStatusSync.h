#pragma once

#include <cstddef>

/**
 * The status (reading, finished, abandoned) and rating of the BookOrbit books on this reader,
 * settled with BookOrbit in both directions by the library sync (BookOrbitLibrarySync). A book
 * marked read in BookOrbit is marked finished here, a book finished or abandoned here is marked
 * so in BookOrbit, and the rating follows the same way. BookOrbitBookStateRules decides; a
 * change made on both sides since the last sync goes to the more recent one.
 *
 * The books are those of the download index (catalog downloads, and the BookOrbit books the
 * device scan recognised), at most BookOrbitBookStates::MAX_BOOKS. prepare() runs before Wi-Fi:
 * it reads each book's finished mark and computes the partial MD5 of the books not hashed yet
 * (MAX_NEW_HASHES a pass, kept in the records). run() asks BookOrbit about them in batches of
 * BATCH books, then sends or applies what changed.
 */
namespace BookOrbitStatusSync {

constexpr size_t MAX_NEW_HASHES = 48;
constexpr size_t BATCH = 40;

struct Summary {
  size_t applied = 0;  // books whose status or rating BookOrbit changed here
  size_t sent = 0;     // books whose status or rating went to BookOrbit
  bool failed = false;
};

void prepare(bool (*cancelled)());
Summary run(bool (*cancelled)());

}  // namespace BookOrbitStatusSync
