#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "BookOrbitHomeLayout.h"
#include "BookOrbitHomeReadingData.h"
#include "BookOrbitHomeStore.h"
#include "RecentBooksStore.h"
#include "reading/ReadingStatsUtils.h"

struct BookReadingStats;
struct GlobalReadingStats;

// What HomeActivity hands the BookOrbit Home. The pointers must stay valid until the
// next begin().
struct BookOrbitHomeSource {
  const std::vector<RecentBook>* books = nullptr;
  const GlobalReadingStats* stats = nullptr;
  const BookReadingStats* currentBookStats = nullptr;
  float currentBookProgress = -1.0f;
  // BookOrbit's abandoned mark on the current book (finished is currentBookStats').
  bool currentBookAbandoned = false;
  const std::string* chapterTitle = nullptr;
  size_t recentBookCount = 0;
  // This device's own count, whichever stats are shown: the snapshot's baseline is one.
  uint32_t localFinishedBooks = 0;
};

// What the BookOrbit Home's pages show. load() reads it all from the SD card, so opening
// Home never waits on the network; the pages only read it.
class BookOrbitHomeModel {
 public:
  // An OpenCatalogBook stop's arg: the snapshot's lists laid end to end, Continue Reading
  // then each shelf.
  static constexpr int kShelfArgBase = BookOrbitHomeSnapshot::CONTINUE_COUNT;
  static constexpr int shelfArg(const int shelf, const int book) {
    return kShelfArgBase + shelf * BookOrbitHomeShelf::BOOK_COUNT + book;
  }

  // The rows under the current book: other recent books, then what the server says is
  // being read elsewhere. Exactly one of the two is set.
  struct Row {
    const RecentBook* local = nullptr;
    const BookOrbitHomeBook* remote = nullptr;
    int remoteArg = 0;
    float progress = -1.0f;
    bool onCard = false;

    // A recent book, or a server book the download index found on the card: the row
    // opens that file, so it shows Play rather than Download.
    bool opensFromCard() const { return local != nullptr || onCard; }
    // The small line under the title (beta4.json `other-N-author`): the card's author for
    // a recent book, the server's for one read elsewhere.
    const char* author() const {
      if (local != nullptr) return local->author.c_str();
      return remote != nullptr ? remote->author : "";
    }
  };

  // trackedStats is SETTINGS.shouldTrackReadingStats(), read by the caller (see
  // BookOrbitHomeUi::begin()).
  void load(const BookOrbitHomeSource& source, bool trackedStats);

  // The server's books being read elsewhere, after the local rows, and which of the
  // snapshot's books are on the card, for the pages that list them (Also Reading, a
  // shelf): load() leaves both unread, with the local rows only, and a second call before
  // the next load() reads nothing.
  void loadServerBooks();

  // What the card holds, for the pages that show it: load() leaves it unread, and a
  // second call before the next load() reads nothing.
  void loadCard();

  // The server book behind an OpenCatalogBook stop.
  const BookOrbitHomeBook* catalogBook(int arg) const;
  // Where the snapshot keeps the shelf listing that source; -1 before a sync fetched it.
  int shelfIndex(const BookOrbitHomeShelfSource& source) const;

  bool hasCurrentBook() const { return data.books != nullptr && !data.books->empty(); }
  // Today's weekday, 0 Monday to 6 Sunday; Sunday when the clock does not know.
  int dayOfWeek() const { return hasToday ? readingStatsDayOfWeekIndex(today.date) : 6; }

  BookOrbitHomeSource data;
  bool showStats = false;
  bool hasAccount = false;
  bool cardEmpty = false;  // no current book, and none on the card to start
  bool hasToday = false;
  ReadingStatsDateTime today;
  BookOrbitHomeReadingData reading;

  std::array<Row, BookOrbitHomeLayout::kHomeBooks - 1> rows{};
  int rowCount = 0;

  // Null without an account or before the first sync. About 2 KB for as long as Home is
  // open: on the heap so the other themes do not pay for it, and fallible because
  // Home has a full local page to fall back on.
  std::unique_ptr<BookOrbitHomeSnapshot> snapshot;
  std::array<uint8_t, BookOrbitHomeSnapshot::SHELVES> shelfOnCard{};  // bit per shelf entry
  // Books the Library's index counted on its last scan; -1 before the first one.
  int32_t cardBookCount = -1;
  int32_t serverBookCount = 0;  // catalog downloads recorded in BookOrbitDownloadIndex
  uint64_t cardTotalBytes = 0;  // 0 when the card did not say, or is FAT32 (see readCardSpace)
  uint64_t cardUsedBytes = 0;

 private:
  void computeRows();

  std::array<float, BookOrbitHomeLayout::kHomeBooks> bookProgress{};
  // Finished or abandoned: left out of the rows under the current book.
  std::array<bool, BookOrbitHomeLayout::kHomeBooks> bookClosed{};
  bool cardLoaded = false;
  bool serverBooksLoaded = false;
};
