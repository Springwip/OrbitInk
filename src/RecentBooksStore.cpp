#include "RecentBooksStore.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Serialization.h>
#include <StoragePaths.h>

#include <algorithm>
#include <iterator>
#include <utility>

namespace {
constexpr uint8_t RECENT_BOOKS_FILE_VERSION = 3;
constexpr char RECENT_BOOKS_FILE_BIN[] = ORBITINK_DATA_DIR "/recent.bin";
constexpr char RECENT_BOOKS_FILE_BAK[] = ORBITINK_DATA_DIR "/recent.bin.bak";
// Longest path, title or author read from an old recent.bin (a damaged length is refused).
constexpr size_t LEGACY_TEXT_MAX = 1024;

void refreshEpubCoverPath(RecentBook& book) {
  if (!book.coverBmpPath.empty() && FsHelpers::hasEpubExtension(book.path)) {
    // Artwork references are disposable; history and the book path stay intact.
    book.coverBmpPath = Epub(book.path, ORBITINK_DATA_DIR).getThumbBmpPath();
    return;
  }
  // Other formats keep the stored path: one saved before the single data folder (beta.3)
  // points into the old one, whose caches the migration moved here.
  constexpr size_t LEGACY_LEN = sizeof(ORBITINK_LEGACY_DATA_DIR "/") - 1;
  if (book.coverBmpPath.compare(0, LEGACY_LEN, ORBITINK_LEGACY_DATA_DIR "/") == 0) {
    book.coverBmpPath = ORBITINK_DATA_DIR "/" + book.coverBmpPath.substr(LEGACY_LEN);
  }
}
}  // namespace

void RecentBooksStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const auto& book : recentBooks) {
    JsonObject obj = arr.add<JsonObject>();
    obj["path"] = book.path;
    obj["title"] = book.title;
    obj["author"] = book.author;
    obj["coverBmpPath"] = book.coverBmpPath;
    obj["coverState"] = static_cast<uint8_t>(book.coverState);
  }
}

bool RecentBooksStore::fromJson(JsonVariantConst doc) {
  // Tolerate a missing/invalid 'books' key (treat as empty list); only a
  // JSON parse error is fatal. A null JsonArray iterates zero times.
  recentBooks.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  recentBooks.reserve(std::min(arr.size(), static_cast<size_t>(MAX_RECENT_BOOKS)));
  for (JsonObjectConst obj : arr) {
    if (recentBooks.size() >= static_cast<size_t>(MAX_RECENT_BOOKS)) break;
    RecentBook book;
    book.path = obj["path"] | "";
    // XTC books are no longer readable: drop them from Home and the Library's recents. A file
    // the firmware wrote, or one in a hidden or system folder, was never a reading either: a
    // log opened in the text reader once must not stay under "Other reading".
    if (FsHelpers::isRetiredBookFormat(book.path) || !FsHelpers::isReadingPath(book.path)) continue;
    book.title = obj["title"] | "";
    book.author = obj["author"] | "";
    book.coverBmpPath = obj["coverBmpPath"] | "";
    const int storedCoverState = obj["coverState"] | 0;
    if (storedCoverState == static_cast<int>(RecentBook::CoverState::Missing)) {
      book.coverState = RecentBook::CoverState::Missing;
    }
    refreshEpubCoverPath(book);
    recentBooks.push_back(book);
  }

  return true;
}

bool RecentBooksStore::saveToFile() const {
  std::lock_guard<std::mutex> lock(storeMutex);
  JsonDocument doc;
  toJson(doc);
  return PersistableStoreBase::writeDocToFileAtomically(getFilePath(), doc);
}

void RecentBooksStore::addOrUpdateBook(const std::string& path, const std::string& title, const std::string& author,
                                       const std::string& coverBmpPath, const RecentBook::CoverState coverState) {
  ensureLoaded();
  if (!FsHelpers::isReadingPath(path)) {
    LOG_DBG("RBS", "Not a reading, kept out of recents: %s", path.c_str());
    return;
  }

  // No-op write suppression adapted from Sichroteph/YACP commit
  // 20af8aee8d3e1d560456753b08d1f52e5488621f (MIT), preserving CrossInk's
  // cover-state metadata.
  bool changed = pruneMissing();

  // Remove existing entry if present
  auto it =
      std::find_if(recentBooks.begin(), recentBooks.end(), [&](const RecentBook& book) { return book.path == path; });
  if (it != recentBooks.end()) {
    changed = changed || it->title != title || it->author != author || it->coverBmpPath != coverBmpPath ||
              it->coverState != coverState;
    it->title = title;
    it->author = author;
    it->coverBmpPath = coverBmpPath;
    it->coverState = coverState;
    if (it != recentBooks.begin()) {
      RecentBook book = std::move(*it);
      recentBooks.erase(it);
      recentBooks.insert(recentBooks.begin(), std::move(book));
      changed = true;
    }
  } else {
    recentBooks.insert(recentBooks.begin(), {path, title, author, coverBmpPath, coverState});
    changed = true;
    if (recentBooks.size() > MAX_RECENT_BOOKS) {
      recentBooks.resize(MAX_RECENT_BOOKS);
    }
  }
  if (changed) saveToFile();
}

bool RecentBooksStore::updateBook(const std::string& path, const std::string& title, const std::string& author,
                                  const std::string& coverBmpPath, const RecentBook::CoverState coverState) {
  ensureLoaded();

  auto it =
      std::find_if(recentBooks.begin(), recentBooks.end(), [&](const RecentBook& book) { return book.path == path; });
  if (it == recentBooks.end()) {
    return false;
  }
  RecentBook& book = *it;
  if (book.title == title && book.author == author && book.coverBmpPath == coverBmpPath &&
      book.coverState == coverState) {
    return true;
  }
  book.title = title;
  book.author = author;
  book.coverBmpPath = coverBmpPath;
  book.coverState = coverState;
  saveToFile();
  return true;
}

bool RecentBooksStore::removeByPath(const std::string& path) {
  ensureLoaded();

  auto it =
      std::find_if(recentBooks.begin(), recentBooks.end(), [&](const RecentBook& book) { return book.path == path; });
  if (it == recentBooks.end()) {
    return false;
  }
  recentBooks.erase(it);
  if (!saveToFile()) {
    LOG_ERR("RBS", "Failed to persist removal of recent book: %s", path.c_str());
  }
  return true;
}

bool RecentBooksStore::updatePath(const std::string& oldPath, const std::string& newPath,
                                  const std::string& oldCachePath, const std::string& newCachePath) {
  ensureLoaded();

  auto it = std::find_if(recentBooks.begin(), recentBooks.end(),
                         [&](const RecentBook& book) { return book.path == oldPath; });
  if (it == recentBooks.end()) {
    return true;
  }
  const RecentBook original = *it;
  it->path = newPath;
  if (!oldCachePath.empty() && !it->coverBmpPath.empty() && it->coverBmpPath.rfind(oldCachePath, 0) == 0) {
    it->coverBmpPath = newCachePath + it->coverBmpPath.substr(oldCachePath.size());
  }
  if (!saveToFile()) {
    *it = original;
    LOG_ERR("RBS", "Failed to persist recent book path update: %s -> %s", oldPath.c_str(), newPath.c_str());
    return false;
  }
  return true;
}

bool RecentBooksStore::isMissing(const RecentBook& book) { return !Storage.exists(book.path.c_str()); }

bool RecentBooksStore::pruneMissing() {
  ensureLoaded();

  const size_t before = recentBooks.size();
  recentBooks.erase(std::remove_if(recentBooks.begin(), recentBooks.end(), &isMissing), recentBooks.end());
  return recentBooks.size() != before;
}

RecentBook RecentBooksStore::getDataFromBook(std::string path) const {
  std::string lastBookFileName = "";
  const size_t lastSlash = path.find_last_of('/');
  if (lastSlash != std::string::npos) {
    lastBookFileName = path.substr(lastSlash + 1);
  }

  // If epub, try to load the metadata for title/author and cover.
  // Use buildIfMissing=false to avoid heavy epub loading on boot; getTitle()/getAuthor() may be
  // blank until the book is opened, and entries with missing title are omitted from recent list.
  if (FsHelpers::hasEpubExtension(lastBookFileName)) {
    Epub epub(path, ORBITINK_DATA_DIR);
    epub.load(false, true, Epub::XLocationLoadMode::Skip);
    return RecentBook{path, epub.getTitle(), epub.getAuthor(), epub.getThumbBmpPath()};
  } else if (FsHelpers::hasTxtExtension(lastBookFileName) || FsHelpers::hasMarkdownExtension(lastBookFileName)) {
    return RecentBook{path, lastBookFileName, "", ""};
  }
  return RecentBook{path, "", "", ""};
}

bool RecentBooksStore::loadFromFile() {
  if (PersistableStore<RecentBooksStore>::loadFromFile()) {
    return true;
  }
  if (hasStoreFile(getFilePath())) {
    return false;
  }

  if (Storage.exists(RECENT_BOOKS_FILE_BIN)) {
    if (loadFromBinaryFile()) {
      // recent.bin is archived only once its books are saved in recent.json.
      if (!saveToFile()) {
        LOG_ERR("RBS", "Failed to save migrated recent books; recent.bin kept");
        return true;
      }
      if (!Storage.rename(RECENT_BOOKS_FILE_BIN, RECENT_BOOKS_FILE_BAK)) {
        LOG_ERR("RBS", "Cannot archive recent.bin");
      }
      LOG_DBG("RBS", "Migrated recent.bin to recent.json");
      return true;
    }
  }

  return false;
}

bool RecentBooksStore::loadFromBinaryFile() {
  HalFile inputFile;
  if (!Storage.openFileForRead("RBS", RECENT_BOOKS_FILE_BIN, inputFile)) {
    LOG_ERR("RBS", "Cannot open recent.bin");
    return false;
  }
  // Every record is read before the list is replaced: a file cut short or unreadable leaves
  // the recent books as they were and stays for the next boot.
  struct Stored {
    std::string path, title, author, coverBmpPath;
  };
  std::vector<Stored> stored;
  uint8_t version = 0;
  uint8_t count = 0;
  bool ok = serialization::tryReadPod(inputFile, version);
  if (ok && version != 1 && version != 2 && version != RECENT_BOOKS_FILE_VERSION) {
    inputFile.close();
    LOG_ERR("RBS", "Deserialization failed: Unknown version %u", version);
    return false;
  }
  ok = ok && serialization::tryReadPod(inputFile, count);
  if (ok) stored.reserve(count);
  for (uint8_t i = 0; ok && i < count; i++) {
    Stored book;
    ok = serialization::tryReadString(inputFile, book.path, LEGACY_TEXT_MAX);
    if (ok && version == 2) {
      // Version 2 wrote a title and author after every path. They used to be read only when
      // the book gave none, which left them in the stream to be read as the next path.
      ok = serialization::tryReadString(inputFile, book.title, LEGACY_TEXT_MAX) &&
           serialization::tryReadString(inputFile, book.author, LEGACY_TEXT_MAX);
    } else if (ok && version == RECENT_BOOKS_FILE_VERSION) {
      ok = serialization::tryReadString(inputFile, book.title, LEGACY_TEXT_MAX) &&
           serialization::tryReadString(inputFile, book.author, LEGACY_TEXT_MAX) &&
           serialization::tryReadString(inputFile, book.coverBmpPath, LEGACY_TEXT_MAX);
    }
    if (ok) stored.push_back(std::move(book));
  }
  inputFile.close();
  if (!ok) {
    LOG_ERR("RBS", "recent.bin is truncated or unreadable; kept for the next boot");
    return false;
  }

  std::vector<RecentBook> books;
  books.reserve(stored.size());
  uint8_t omitted = 0;
  for (auto& book : stored) {
    if (version != RECENT_BOOKS_FILE_VERSION) {
      // Old versions: paths only; the book itself gives the rest.
      RecentBook fromBook = getDataFromBook(book.path);
      if (fromBook.title.empty() && fromBook.author.empty() && version == 2) {
        // Fall back to what the store kept
        books.push_back({book.path, book.title, book.author, ""});
      } else {
        books.push_back(std::move(fromBook));
      }
      continue;
    }
    // Omit books with missing title (e.g. saved before metadata was available)
    if (book.title.empty()) {
      omitted++;
      continue;
    }
    RecentBook recent{book.path, book.title, book.author, book.coverBmpPath};
    refreshEpubCoverPath(recent);
    books.push_back(std::move(recent));
  }
  if (omitted > 0) LOG_DBG("RBS", "Omitted %u recent book(s) with missing title", omitted);
  recentBooks = std::move(books);
  return true;
}
