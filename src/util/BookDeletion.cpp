#include "BookDeletion.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <StoragePaths.h>

#include <algorithm>
#include <iterator>

#include "BookmarkStore.h"
#include "ClippingStore.h"
#include "util/BookContentId.h"

namespace BookDeletion {
namespace {

// The Library index as the last scan left it: each book of the same size is hashed (about 11
// reads of 1 KB), which hardly ever means more than the copy itself.
std::string copyInLibrary(const Book& book) {
  library::LibraryIndexFile index;
  if (!Storage.exists(library::libraryIndexPath()) ||
      (!index.open(library::libraryIndexPath()) && !index.openForReconciliation(library::libraryIndexPath()))) {
    return {};
  }
  library::ClixRecord record{};
  std::string path;
  for (uint16_t i = 0; i < index.bookCount(); ++i) {
    if (!index.readRecord(i, record)) return {};
    if (record.fileSize != book.size || !index.readPath(record, path) || path == book.path) continue;
    if (Storage.exists(path.c_str()) && BookContentId::contentHash(path) == book.contentHash) return path;
  }
  return {};
}

const char* bookType(const std::string& path) {
  if (FsHelpers::hasEpubExtension(path)) return "epub";
  if (FsHelpers::hasTxtExtension(path) || FsHelpers::hasMarkdownExtension(path)) return "txt";
  return nullptr;
}

}  // namespace

Book describe(const std::string& path) {
  Book book{path, BookContentId::contentHash(path)};
  HalFile file = Storage.open(path.c_str());
  if (file) {
    book.size = static_cast<uint32_t>(file.fileSize());
    file.close();
  }
  return book;
}

std::string otherCopy(const Book& book) {
  const char* type = bookType(book.path);
  if (!type || book.contentHash.empty()) return {};
  const std::string noted[] = {BookmarkStore::bookPathForHash(book.contentHash, type),
                               ClippingStore::bookPathForHash(book.contentHash, type)};
  const auto copy = std::find_if(std::begin(noted), std::end(noted), [&book](const std::string& path) {
    return !path.empty() && path != book.path && Storage.exists(path.c_str()) &&
           BookContentId::contentHash(path) == book.contentHash;
  });
  if (copy != std::end(noted)) return *copy;
  return copyInLibrary(book);
}

void forget(const Book& book) {
  const char* type = bookType(book.path);
  if (!type) return;
  const bool epub = FsHelpers::hasEpubExtension(book.path);
  if (epub) Epub(book.path, ORBITINK_DATA_DIR).clearCache();

  // A book without notes needs no search of the Library.
  const bool hasNotes = BookmarkStore::hasStoreForHash(book.contentHash, type) ||
                        (epub && ClippingStore::hasStoreForHash(book.contentHash, type));
  const std::string copy = hasNotes ? otherCopy(book) : std::string();
  if (!copy.empty()) {
    LOG_INF("BKDEL", "Notes of %s kept for its copy %s", book.path.c_str(), copy.c_str());
    if (!BookmarkStore::handToCopy(book.contentHash, book.path, copy, type) ||
        (epub && !ClippingStore::migrateForFilePath(book.path, copy, "", "", type))) {
      LOG_ERR("BKDEL", "Notes of %s listed again once %s is opened", book.path.c_str(), copy.c_str());
    }
    return;
  }
  BookmarkStore::deleteForFilePath(book.path, type, book.contentHash);
  if (epub) ClippingStore::deleteForFilePath(book.path, type, book.contentHash);
}

bool remove(const std::string& path) {
  const Book book = describe(path);
  if (!Storage.remove(path.c_str())) {
    LOG_ERR("BKDEL", "Failed to delete file: %s", path.c_str());
    return false;
  }
  forget(book);
  return true;
}

}  // namespace BookDeletion
