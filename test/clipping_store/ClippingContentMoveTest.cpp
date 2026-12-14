#include <HalStorage.h>

#include <algorithm>
#include <cassert>
#include <vector>

#include "ClippingStore.h"
#include "activities/reader/ReadingStatsUtils.h"

bool ReadingStatsDate::isValid() const { return false; }
uint32_t readingStatsDayIndex(const ReadingStatsDate&) { return 0; }
void SyncPending::SessionMarker::mark(const std::string&, uint8_t) {}

namespace {
constexpr char BOOK[] = "/books/book.epub";
constexpr char MOVED[] = "/Read/book.epub";
ClippingStore& store = ClippingStore::getInstance();

std::vector<ClippedBookEntry> listed() {
  std::vector<ClippedBookEntry> books;
  assert(ClippingStore::getAllClippedBooks(books));
  return books;
}
}  // namespace

// A book marked finished moves to /Read: its content-keyed store keeps its name, and
// migrateForFilePath() must point the header at the new path, or Saved items (which
// skips a header whose book is gone) loses the book until it is opened again.
int main() {
  fake::reset();
  fake::add(BOOK);
  assert(store.loadForBook(BOOK, "Title", "Author", "epub"));
  assert(store.addClipping(0, 0, 0, 1, 0, 2, 3, "Chapter", 0, "passage", UINT16_MAX, 123) ==
         ClippingStore::AddResult::Added);
  store.unload();
  auto books = listed();
  assert(books.size() == 1 && books[0].bookPath == BOOK);

  fake::add("/Read", "");
  assert(Storage.rename(BOOK, MOVED));
  assert(ClippingStore::migrateForFilePath(BOOK, MOVED, "Title", "Author", "epub"));
  books = listed();
  assert(books.size() == 1);
  assert(books[0].bookPath == MOVED && books[0].bookTitle == "Title" && books[0].bookAuthor == "Author");
  assert(books[0].count == 1);

  // The store still loads at the new path with its clipping.
  assert(store.loadForBook(MOVED, "Title", "Author", "epub"));
  assert(store.clippingCount() == 1);
  std::string text;
  assert(store.readClippingText(0, text) && text == "passage");
  store.unload();
  return 0;
}
