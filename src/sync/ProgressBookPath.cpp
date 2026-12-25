#include "ProgressBookPath.h"

#include <FsHelpers.h>
#include <StoragePaths.h>

#include <string_view>

#include "SyncFiles.h"
#include "activities/reader/EpubReaderUtils.h"

namespace {
constexpr char CACHE_ROOT[] = ORBITINK_DATA_DIR;
constexpr char PATH_FILE[] = "/progress-path.bin";
constexpr uint8_t VERSION = 1;
constexpr size_t MAX_BOOK_PATH = 1024;

bool validBookPath(std::string_view path) {
  if (path.size() > MAX_BOOK_PATH || !path.starts_with('/') || !FsHelpers::hasEpubExtension(path)) return false;
  path.remove_prefix(1);
  while (!path.empty()) {
    const auto slash = path.find('/');
    const auto part = path.substr(0, slash);
    if (part.starts_with('.') || !FsHelpers::isSafePathComponent(part)) return false;
    if (slash == std::string_view::npos) return true;
    path.remove_prefix(slash + 1);
  }
  return false;
}

bool hasProgress(const std::string& cachePath) {
  EpubReaderUtils::Progress saved;
  return EpubReaderUtils::loadProgressPath(cachePath + "/progress.bin", saved, "BookPath") && saved.hasPageCount &&
         saved.pageNumber >= 0 && saved.pageNumber < saved.pageCount && saved.spineIndex >= 0;
}

bool readPath(const std::string& cachePath, std::string& bookPath) {
  const auto path = cachePath + PATH_FILE;
  SyncFiles::Reader file(path.c_str());
  uint8_t version = 0;
  return file.open() != SyncFiles::Reader::Source::None && file.pod(version) && version == VERSION &&
         file.string16(bookPath, MAX_BOOK_PATH) && file.atEnd() && validBookPath(bookPath) &&
         Epub::cachePathForFilePath(bookPath, CACHE_ROOT) == cachePath;
}

bool writePath(const std::string& cachePath, const std::string& bookPath) {
  if (!validBookPath(bookPath) || Epub::cachePathForFilePath(bookPath, CACHE_ROOT) != cachePath) return false;
  const auto path = cachePath + PATH_FILE;
  SyncFiles::Writer file(path.c_str());
  if (file.open() && file.pod(VERSION) && file.string16(bookPath) && file.commit()) return true;
  LOG_ERR("BookPath", "Cannot record EPUB progress path");
  return false;
}
}  // namespace

void ProgressBookPath::remember(const std::string& bookPath, const std::string& cachePath) {
  if (!Storage.exists((cachePath + PATH_FILE).c_str())) writePath(cachePath, bookPath);
}

void ProgressBookPath::updateMoved(const std::string& bookPath, const std::string& cachePath) {
  if (hasProgress(cachePath)) writePath(cachePath, bookPath);
}

bool ProgressBookPath::recorded(const std::string& cachePath, std::string& bookPath) {
  return readPath(cachePath, bookPath);
}
