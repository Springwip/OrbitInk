#include "BookOrbitHomeModel.h"

#include <Arduino.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "BookOrbitCredentialStore.h"
#include "BookOrbitDownloadIndex.h"
#include "activities/home/RecentBookProgress.h"
#include "util/CardSpace.h"

namespace {
// Every server book Home shows, asked about in one pass over the download index.
struct OnCard {
  static constexpr int CONTINUE = BookOrbitHomeSnapshot::CONTINUE_COUNT;
  static constexpr int SHELF_BOOKS = BookOrbitHomeShelf::BOOK_COUNT;
  static constexpr int BOOKS = CONTINUE + BookOrbitHomeSnapshot::SHELVES * SHELF_BOOKS;
  int64_t ids[BOOKS] = {};
  size_t count = 0;
  size_t continueCount = 0;             // the Continue Reading books come first in ids
  uint32_t found = 0;                   // bit i: ids[i] is on the card
  std::string continuePaths[CONTINUE];  // where they are, for the recent-book check

  bool has(const size_t i) const { return ((found >> i) & 1u) != 0; }
};
static_assert(OnCard::BOOKS <= 32, "one bit per book");
static_assert(OnCard::SHELF_BOOKS <= 8, "one bit per shelf entry");

// The last answer, for the boot: asking again reads the whole index and opens every
// matched book for its size, half a second for a full set of shelves. It stands while the
// same books are asked about, the index was not rewritten and no book file was added,
// moved or removed (library::libraryPathRevision(), which every such change advances).
// The three paths are a few dozen bytes of heap, kept between two Homes.
struct OnCardMemo {
  bool valid = false;
  uint32_t books = 0;
  uint32_t indexRevision = 0;
  uint32_t pathRevision = 0;
  uint32_t found = 0;
  std::string continuePaths[OnCard::CONTINUE];
};
OnCardMemo onCardMemo;

uint32_t booksHash(const OnCard& asked) {
  uint32_t hash = 2166136261u;
  const auto mix = [&hash](const uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) hash = (hash ^ static_cast<uint8_t>(value >> shift)) * 16777619u;
  };
  mix(asked.count);
  mix(asked.continueCount);
  for (size_t i = 0; i < asked.count; i++) mix(static_cast<uint64_t>(asked.ids[i]));
  return hash;
}

void lookUpOnCard(OnCard& onCard) {
  const uint32_t books = booksHash(onCard);
  const uint32_t indexRevision = BookOrbitDownloadIndex::revision();
  const uint32_t pathRevision = library::libraryPathRevision();
  OnCardMemo& memo = onCardMemo;
  if (memo.valid && memo.books == books && memo.indexRevision == indexRevision && memo.pathRevision == pathRevision) {
    onCard.found = memo.found;
    for (size_t i = 0; i < onCard.continueCount; i++) onCard.continuePaths[i] = memo.continuePaths[i];
    return;
  }
  // An index that could not be read through is asked again by the next load.
  memo.valid = BookOrbitDownloadIndex::lookupAll(
      onCard.ids, onCard.count,
      [](const size_t i, const std::string& path, void* context) {
        auto& on = *static_cast<OnCard*>(context);
        on.found |= 1u << i;
        if (i < on.continueCount) on.continuePaths[i] = path;
      },
      &onCard);
  memo.books = books;
  // Read again: the lookup rewrites the index when it drops entries whose file is gone.
  memo.indexRevision = BookOrbitDownloadIndex::revision();
  memo.pathRevision = pathRevision;
  memo.found = onCard.found;
  for (size_t i = 0; i < OnCard::CONTINUE; i++) memo.continuePaths[i] = onCard.continuePaths[i];
}

// Counting the used space froze Home at every start on slow FAT32 cards (#110), so only
// exFAT cards get a storage bar (see CardSpace). The card is asked once per boot; every
// download and file transfer ends in a restart, which renews it.
void readCardSpace(uint64_t& total, uint64_t& used) {
  static bool read = false;
  static uint64_t cachedTotal = 0;
  static uint64_t cachedUsed = 0;
  if (!read) {
    read = true;
    const unsigned long start = millis();
#ifndef SIMULATOR
    // The host storage shim does not expose card capacity.
    if (CardSpace::isQuickToCount()) {
      cachedTotal = Storage.totalBytes();
      cachedUsed = Storage.usedBytes();
    }
#endif
    LOG_DBG("HOME", "Card space read in %lu ms (used=%llu total=%llu)", millis() - start,
            static_cast<unsigned long long>(cachedUsed), static_cast<unsigned long long>(cachedTotal));
  }
  total = cachedTotal;
  used = cachedUsed;
}
}  // namespace

void BookOrbitHomeModel::load(const BookOrbitHomeSource& source, const bool trackedStats) {
  data = source;
  showStats = trackedStats;
  hasAccount = BOOKORBIT_STORE.hasCredentials();
  cardEmpty = !hasCurrentBook() && library::cardHasNoBook();
  hasToday = getCurrentLocalReadingStatsDateTimeAnyClock(today);

  snapshot.reset();
  if (hasAccount) {
    snapshot = makeUniqueNoThrow<BookOrbitHomeSnapshot>();
    if (snapshot && !BookOrbitHomeStore::load(*snapshot)) snapshot.reset();
  }

  cardLoaded = false;
  serverBooksLoaded = false;
  cardBookCount = -1;
  serverBookCount = 0;
  cardTotalBytes = 0;
  cardUsedBytes = 0;

  bookProgress.fill(-1.0f);
  bookClosed.fill(false);
  if (data.books != nullptr) {
    BookOrbitBookStates::AbandonedBooks abandoned;
    const size_t count = std::min<size_t>(data.books->size(), bookProgress.size());
    for (size_t i = 0; i < count; i++) {
      const RecentBook& book = (*data.books)[i];
      if (i == 0) {
        bookProgress[i] = data.currentBookProgress;
      } else {
        const auto state = RecentBookProgress::loadListState(book, abandoned);
        bookProgress[i] = state.percent;
        bookClosed[i] = state.closed != RecentBookProgress::Closed::No;
      }
    }
  }
  computeRows();

  reading.compute(data, snapshot.get(), showStats, hasToday, today);
}

void BookOrbitHomeModel::computeRows() {
  rowCount = 0;
  rows.fill(Row{});
  const int localBooks = data.books != nullptr ? static_cast<int>(data.books->size()) : 0;
  for (int i = 1; i < localBooks && rowCount < static_cast<int>(rows.size()); i++) {
    // Other reads are books in progress: a finished or abandoned one is left out.
    if (i < static_cast<int>(bookClosed.size()) && bookClosed[static_cast<size_t>(i)]) continue;
    Row& row = rows[static_cast<size_t>(rowCount++)];
    row.local = &(*data.books)[static_cast<size_t>(i)];
    row.progress = bookProgress[static_cast<size_t>(i)];
    row.onCard = true;
  }

  shelfOnCard.fill(0);
}

void BookOrbitHomeModel::loadServerBooks() {
  if (serverBooksLoaded) return;
  serverBooksLoaded = true;
  if (!snapshot) return;

  const int localBooks = data.books != nullptr ? static_cast<int>(data.books->size()) : 0;
  const auto isRecentBook = [this, localBooks](const char* title, const std::string& path) {
    for (int i = 0; i < localBooks; i++) {
      const RecentBook& book = (*data.books)[static_cast<size_t>(i)];
      if (book.title == title || (!path.empty() && book.path == path)) return true;
    }
    return false;
  };
  OnCard onCard;
  const int continueCount = std::min<int>(snapshot->continueCount, OnCard::CONTINUE);
  for (int i = 0; i < continueCount; i++) onCard.ids[onCard.count++] = snapshot->continueReading[i].id;
  onCard.continueCount = onCard.count;
  const int shelfCount = std::min<int>(snapshot->shelfCount, BookOrbitHomeSnapshot::SHELVES);
  std::array<size_t, BookOrbitHomeSnapshot::SHELVES> shelfStart{};
  for (int s = 0; s < shelfCount; s++) {
    shelfStart[s] = onCard.count;
    const int books = std::min<int>(snapshot->shelves[s].count, OnCard::SHELF_BOOKS);
    for (int b = 0; b < books; b++) onCard.ids[onCard.count++] = snapshot->shelves[s].books[b].id;
  }
  lookUpOnCard(onCard);

  for (int i = 0; i < continueCount && rowCount < static_cast<int>(rows.size()); i++) {
    const BookOrbitHomeBook& book = snapshot->continueReading[i];
    if (isRecentBook(book.title, onCard.continuePaths[i])) continue;  // empty when not on the card
    Row& row = rows[static_cast<size_t>(rowCount++)];
    row.remote = &book;
    row.remoteArg = i;
    row.progress = book.progress != BookOrbitHomeBook::NO_PROGRESS ? static_cast<float>(book.progress) : -1.0f;
    row.onCard = onCard.has(static_cast<size_t>(i));
  }
  for (int s = 0; s < shelfCount; s++) {
    uint8_t mask = 0;
    const int books = std::min<int>(snapshot->shelves[s].count, OnCard::SHELF_BOOKS);
    for (int b = 0; b < books; b++) {
      if (onCard.has(shelfStart[s] + static_cast<size_t>(b))) mask |= static_cast<uint8_t>(1u << b);
    }
    shelfOnCard[s] = mask;
  }
}

void BookOrbitHomeModel::loadCard() {
  if (cardLoaded) return;
  cardLoaded = true;
  // Only the index header is read: the count as of the Library's last scan, no card walk.
  // The index's own open logs a missing file, so a card the Library never scanned is
  // probed first; once a boot has seen the index, it is opened without the probe.
  static bool indexSeen = false;
  if (indexSeen || Storage.exists(library::libraryIndexPath())) {
    indexSeen = true;
    library::LibraryIndexFile index;
    if (index.open(library::libraryIndexPath())) cardBookCount = index.bookCount();
  }
  if (hasAccount) serverBookCount = static_cast<int32_t>(BookOrbitDownloadIndex::recordedCount());
  readCardSpace(cardTotalBytes, cardUsedBytes);
}

const BookOrbitHomeBook* BookOrbitHomeModel::catalogBook(const int arg) const {
  if (!snapshot || arg < 0) return nullptr;
  if (arg < kShelfArgBase) return &snapshot->continueReading[arg];
  const int shelf = (arg - kShelfArgBase) / BookOrbitHomeShelf::BOOK_COUNT;
  if (shelf >= snapshot->shelfCount || shelf >= BookOrbitHomeSnapshot::SHELVES) return nullptr;
  return &snapshot->shelves[shelf].books[(arg - kShelfArgBase) % BookOrbitHomeShelf::BOOK_COUNT];
}

int BookOrbitHomeModel::shelfIndex(const BookOrbitHomeShelfSource& source) const {
  if (!snapshot) return -1;
  const BookOrbitHomeShelf* shelf = BookOrbitHomeStore::findShelf(*snapshot, source);
  return shelf != nullptr ? static_cast<int>(shelf - snapshot->shelves) : -1;
}
