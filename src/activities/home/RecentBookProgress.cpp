#include "RecentBookProgress.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <OwnedFileSwap.h>
#include <Serialization.h>
#include <StoragePaths.h>
#include <Txt.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "RecentBooksStore.h"
#include "activities/reader/EpubReaderUtils.h"
#include "reading/BookReadingStats.h"
#include "util/FileContentEquals.h"

namespace {
constexpr uint32_t EPUB_PERCENT_CACHE_MAGIC = 0x45505250;  // "EPRP"
constexpr uint8_t EPUB_PERCENT_CACHE_VERSION = 1;
constexpr char EPUB_PERCENT_CACHE_FILE[] = "/progress_percent.bin";
constexpr uint32_t TXT_CACHE_MAGIC = 0x54585449;  // "TXTI"
constexpr uint8_t TXT_CACHE_VERSION = 9;

float clampProgressPercent(const float progress) { return std::clamp(progress, 0.0f, 100.0f); }

std::string epubPercentCachePath(const std::string& cachePath) { return cachePath + EPUB_PERCENT_CACHE_FILE; }

float loadCachedEpubPercentFromCachePath(const std::string& cachePath) {
  if (cachePath.empty()) {
    return -1.0f;
  }

  FsFile file;
  // A book not opened since its cache was cleared has no percent file: no log line for it.
  const std::string percentPath = epubPercentCachePath(cachePath);
  if (!Storage.exists(percentPath.c_str()) || !Storage.openFileForRead("RBPR", percentPath, file)) {
    return -1.0f;
  }

  uint32_t magic = 0;
  uint8_t version = 0;
  uint16_t basisPoints = 0;
  const bool readOk = serialization::tryReadPod(file, magic) && serialization::tryReadPod(file, version) &&
                      serialization::tryReadPod(file, basisPoints);
  file.close();
  if (!readOk || magic != EPUB_PERCENT_CACHE_MAGIC || version != EPUB_PERCENT_CACHE_VERSION || basisPoints > 10000) {
    return -1.0f;
  }

  return static_cast<float>(basisPoints) / 100.0f;
}

void saveCachedEpubPercentToCachePath(const std::string& cachePath, const float progress) {
  if (cachePath.empty() || progress < 0.0f) {
    return;
  }

  const float clamped = clampProgressPercent(progress);
  const uint16_t basisPoints = static_cast<uint16_t>((clamped * 100.0f) + 0.5f);

  // Keep the existing packed seven-byte format, without struct padding.
  uint8_t data[sizeof(EPUB_PERCENT_CACHE_MAGIC) + sizeof(EPUB_PERCENT_CACHE_VERSION) + sizeof(basisPoints)];
  memcpy(data, &EPUB_PERCENT_CACHE_MAGIC, sizeof(EPUB_PERCENT_CACHE_MAGIC));
  data[sizeof(EPUB_PERCENT_CACHE_MAGIC)] = EPUB_PERCENT_CACHE_VERSION;
  memcpy(data + sizeof(EPUB_PERCENT_CACHE_MAGIC) + sizeof(EPUB_PERCENT_CACHE_VERSION), &basisPoints,
         sizeof(basisPoints));
  const std::string path = epubPercentCachePath(cachePath);
  if (fileContentEquals("RBPR", path.c_str(), data, sizeof(data))) return;

  FsFile file;
  if (!Storage.openFileForWrite("RBPR", path, file)) {
    LOG_ERR("RBPR", "failed to open EPUB percent cache for write: %s", cachePath.c_str());
    return;
  }

  const bool writeOk = file.write(data, sizeof(data)) == sizeof(data) && file.sync();
  file.close();
  if (!writeOk) {
    LOG_ERR("RBPR", "failed to write EPUB percent cache: %s", cachePath.c_str());
  }
}

float loadEpubSizeProgressPercentFromCachePath(const std::string& cachePath) {
  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgressPath(cachePath + "/progress.bin", progress, "RBPR")) {
    return -1.0f;
  }
  if (!progress.hasPageCount || progress.pageCount <= 0) {
    return -1.0f;
  }

  float progressPercent = -1.0f;
  {
    BookMetadataCache metadata(cachePath);
    if (!metadata.load()) {
      return -1.0f;
    }
    if (progress.spineIndex < 0 || progress.spineIndex >= metadata.getSpineCount()) {
      return -1.0f;
    }

    const size_t bookSize = metadata.getSpineCumulativeSize(metadata.getSpineCount() - 1);
    if (bookSize == 0) {
      return -1.0f;
    }

    const size_t prevChapterSize =
        progress.spineIndex >= 1 ? metadata.getSpineCumulativeSize(progress.spineIndex - 1) : 0;
    const size_t currentChapterSize = metadata.getSpineCumulativeSize(progress.spineIndex) - prevChapterSize;
    const float chapterProgress =
        std::clamp(static_cast<float>(progress.pageNumber + 1) / static_cast<float>(progress.pageCount), 0.0f, 1.0f);
    const float totalProgress =
        static_cast<float>(prevChapterSize) + (static_cast<float>(currentChapterSize) * chapterProgress);
    progressPercent = clampProgressPercent((totalProgress / static_cast<float>(bookSize)) * 100.0f);
  }
  // Browsing computes a missing percentage in memory; the reader persists it on save.
  return progressPercent;
}

// The percentage and the finished flag, without opening the book.
RecentBookProgress::ListState loadEpubListState(const RecentBook& book) {
  const std::string cachePath =
      book.cachePath.empty() ? Epub::resolveCachePathForFilePath(book.path, ORBITINK_DATA_DIR) : book.cachePath;
  if (BookReadingStats::peekCompleted(cachePath)) {
    return {RecentBookProgress::shownBookPercent(-1.0f, true), RecentBookProgress::Closed::Finished};
  }
  const float cachedProgress = loadCachedEpubPercentFromCachePath(cachePath);
  return {cachedProgress >= 0.0f ? cachedProgress : loadEpubSizeProgressPercentFromCachePath(cachePath),
          RecentBookProgress::Closed::No};
}

float loadEpubProgressPercent(const RecentBook& book) {
  Epub epub(book.path, ORBITINK_DATA_DIR);
  if (!epub.load(false, true)) {
    return -1.0f;
  }

  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgress(epub, progress, "RBPR") || !progress.hasPageCount) {
    return -1.0f;
  }

  if (progress.pageCount <= 0) {
    return 0.0f;
  }

  const float chapterProgress = static_cast<float>(progress.pageNumber + 1) / static_cast<float>(progress.pageCount);
  const float progressPercent =
      clampProgressPercent(epub.calculateProgress(progress.spineIndex, chapterProgress) * 100.0f);
  // Leave percentage-cache writes to the reader.
  return RecentBookProgress::shownBookPercent(progressPercent, BookReadingStats::peekCompleted(epub.getCachePath()));
}

float loadTxtProgressPercent(const RecentBook& book) {
  Txt txt(book.path, ORBITINK_DATA_DIR);
  if (!txt.load()) {
    return -1.0f;
  }

  FsFile progressFile;
  if (!OwnedFileSwap::recover(txt.getCachePath() + "/progress.bin") ||
      !Storage.openFileForRead("RBPR", txt.getCachePath() + "/progress.bin", progressFile)) {
    return -1.0f;
  }

  // TXT progress starts with a 16-bit page number; the remaining bytes are a
  // file offset used only to restore the reader page.
  // Read the reader's four-byte minimum so an interrupted write is rejected,
  // then decode only its two-byte page field.
  uint8_t progressData[4];
  const int progressBytes = progressFile.read(progressData, sizeof(progressData));
  progressFile.close();
  if (progressBytes != static_cast<int>(sizeof(progressData))) {
    return -1.0f;
  }

  const uint16_t currentPage = static_cast<uint16_t>(progressData[0]) | (static_cast<uint16_t>(progressData[1]) << 8);

  FsFile indexFile;
  if (!Storage.openFileForRead("RBPR", txt.getCachePath() + "/index.bin", indexFile)) {
    return -1.0f;
  }

  uint32_t magic = 0;
  uint8_t version = 0;
  uint32_t fileSize = 0;
  int8_t characterSpacing = 0;
  int32_t cachedWidth = 0;
  int32_t cachedLines = 0;
  int32_t fontId = 0;
  int32_t verticalMargin = 0;
  int32_t horizontalMargin = 0;
  uint8_t alignment = 0;
  uint32_t totalPages = 0;
  const bool readOk =
      serialization::tryReadPod(indexFile, magic) && serialization::tryReadPod(indexFile, version) &&
      serialization::tryReadPod(indexFile, fileSize) && serialization::tryReadPod(indexFile, characterSpacing) &&
      serialization::tryReadPod(indexFile, cachedWidth) && serialization::tryReadPod(indexFile, cachedLines) &&
      serialization::tryReadPod(indexFile, fontId) && serialization::tryReadPod(indexFile, verticalMargin) &&
      serialization::tryReadPod(indexFile, horizontalMargin) && serialization::tryReadPod(indexFile, alignment) &&
      serialization::tryReadPod(indexFile, totalPages);
  indexFile.close();
  if (!readOk) {
    return -1.0f;
  }
  (void)characterSpacing;
  (void)cachedWidth;
  (void)cachedLines;
  (void)fontId;
  (void)verticalMargin;
  (void)horizontalMargin;
  (void)alignment;

  if (magic != TXT_CACHE_MAGIC || (version < 5 || version > TXT_CACHE_VERSION) || fileSize != txt.getFileSize() ||
      totalPages == 0) {
    return -1.0f;
  }

  return clampProgressPercent((static_cast<float>(currentPage + 1) / static_cast<float>(totalPages)) * 100.0f);
}
}  // namespace

void RecentBookProgress::clearCachedEpubPercent(const std::string& cachePath) {
  if (cachePath.empty()) return;
  const std::string path = epubPercentCachePath(cachePath);
  if (Storage.exists(path.c_str()) && !Storage.remove(path.c_str())) {
    LOG_ERR("RBPR", "failed to remove EPUB percent cache: %s", cachePath.c_str());
  }
}

float RecentBookProgress::loadPercent(const RecentBook& book) {
  if (FsHelpers::hasEpubExtension(book.path)) {
    return loadEpubProgressPercent(book);
  }
  if (FsHelpers::hasTxtExtension(book.path) || FsHelpers::hasMarkdownExtension(book.path)) {
    return loadTxtProgressPercent(book);
  }
  return -1.0f;
}

float RecentBookProgress::loadCachedEpubPercent(const RecentBook& book) {
  if (!FsHelpers::hasEpubExtension(book.path)) {
    return -1.0f;
  }
  return loadEpubListState(book).percent;
}

RecentBookProgress::ListState RecentBookProgress::loadListState(const RecentBook& book,
                                                                BookOrbitBookStates::AbandonedBooks& abandoned) {
  if (!FsHelpers::hasEpubExtension(book.path)) return {loadPercent(book), Closed::No};
  ListState state = loadEpubListState(book);
  if (state.closed == Closed::No && abandoned.contains(book.path)) state.closed = Closed::Abandoned;
  return state;
}

const char* RecentBookProgress::closedLabel(const Closed closed) {
  switch (closed) {
    case Closed::Finished:
      return tr(STR_COMPLETE);
    case Closed::Abandoned:
      return tr(STR_BOOK_ABANDONED);
    case Closed::No:
      break;
  }
  return nullptr;
}

void RecentBookProgress::saveCachedEpubPercent(const std::string& cachePath, const float progress) {
  saveCachedEpubPercentToCachePath(cachePath, progress);
}

void RecentBookProgress::saveCachedEpubPercent(const Epub& epub, const int spineIndex, const int currentPage,
                                               const int pageCount) {
  if (pageCount <= 0) {
    return;
  }

  const float chapterProgress = static_cast<float>(currentPage + 1) / static_cast<float>(pageCount);
  const float progressPercent = clampProgressPercent(epub.calculateProgress(spineIndex, chapterProgress) * 100.0f);
  saveCachedEpubPercentToCachePath(epub.getCachePath(), progressPercent);
}

bool RecentBookProgress::hasPercent(const float progress) { return progress >= 0.0f; }

std::string RecentBookProgress::formatPercent(const float progress) {
  if (!hasPercent(progress)) {
    return "";
  }
  char buffer[12];
  snprintf(buffer, sizeof(buffer), "%d\xC2\xA0%%", shownPercent(progress));
  return buffer;
}
