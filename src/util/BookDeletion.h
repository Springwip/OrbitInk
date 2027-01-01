#pragma once

#include <cstdint>
#include <string>

/**
 * Deletes a book with what the card keeps for it: its cache, named by its path, and its
 * bookmarks and highlights, named by its content (BookContentId). Two copies of the same file
 * share those, so they stay as long as another copy is on the card.
 */
namespace BookDeletion {

// What must be known of a book before its file goes.
struct Book {
  std::string path;
  std::string contentHash;
  uint32_t size = 0;
};
Book describe(const std::string& path);

// Deletes the file, then what the card keeps for it. False, with nothing lost, when the file
// could not be deleted.
bool remove(const std::string& path);

// The second half alone, for a book whose file is already gone (a deleted folder).
void forget(const Book& book);

// Another copy of `book` on the card: the one its bookmarks or highlights were last opened
// from, or one the Library lists. Empty when there is none.
std::string otherCopy(const Book& book);

}  // namespace BookDeletion
