#include "RecentBookData.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <functional>

#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/BookStatsTracking.h"
#include "activities/reader/EpubReaderUtils.h"

namespace RecentBookData {

std::string cachePath(const RecentBook& book) {
  if (!book.cachePath.empty()) return book.cachePath;  // resolved once by HomeActivity::loadRecentBooks()
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub::resolveCachePathForFilePath(book.path, "/.crosspoint");
  }
  if (FsHelpers::hasXtcExtension(book.path)) {
    return "/.crosspoint/xtc_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  if (FsHelpers::hasTxtExtension(book.path) || FsHelpers::hasMarkdownExtension(book.path)) {
    return "/.crosspoint/txt_" + std::to_string(std::hash<std::string>{}(book.path));
  }
  return "";
}

BookReadingStats visibleStats(const RecentBook& book, BookReadingStats stats) {
  if (!BookStatsTracking::isEnabled(cachePath(book))) {
    BookReadingStats paceOnly;
    paceOnly.setAverageForwardPageMillis(stats.averageForwardPageMillis());
    paceOnly.paceSampleCount = stats.paceSampleCount;
    paceOnly.estimatedTimeLeftSeconds = stats.estimatedTimeLeftSeconds;
    return paceOnly;
  }
  return stats;
}

BookReadingStats loadStats(const RecentBook& book) {
  if (!FsHelpers::hasEpubExtension(book.path) && !FsHelpers::hasXtcExtension(book.path)) {
    return BookReadingStats{};
  }
  return visibleStats(book, BookReadingStats::load(cachePath(book)));
}

float loadProgress(const RecentBook& book) {
  return FsHelpers::hasEpubExtension(book.path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                : RecentBookProgress::loadPercent(book);
}

namespace {
// The last chapter title Home read, so coming back from the same chapter skips the
// metadata load (book.bin header, strings and lookup table) before the first paint. The
// title only depends on book.bin and the spine index; book.bin's size stands in for its
// identity, since a rebuild for a changed file rewrites it.
struct ChapterTitleMemo {
  std::string cachePath;
  int spineIndex = -1;
  size_t bookBinSize = 0;
  std::string title;
};
ChapterTitleMemo chapterTitleMemo;
}  // namespace

std::string loadEpubChapterTitle(const RecentBook& book) {
  if (!FsHelpers::hasEpubExtension(book.path)) return {};
  const std::string cache = cachePath(book);
  EpubReaderUtils::Progress progress;
  if (!EpubReaderUtils::loadProgressPath(cache + "/progress.bin", progress, "HOME")) {
    return {};
  }

  // 0 when book.bin cannot be opened (an interrupted swap load() recovers, say): no memo then.
  size_t bookBinSize = 0;
  {
    HalFile bookBin = Storage.open((cache + "/book.bin").c_str(), O_RDONLY);
    if (bookBin) {
      bookBinSize = bookBin.size();
      bookBin.close();
    }
  }
  ChapterTitleMemo& memo = chapterTitleMemo;
  if (bookBinSize > 0 && memo.spineIndex == progress.spineIndex && memo.bookBinSize == bookBinSize &&
      memo.cachePath == cache) {
    return memo.title;
  }
  memo.spineIndex = -1;  // stays unset unless the load below succeeds

  // This metadata owner contains several strings and file handles. Keep it off
  // the small activity stack, and never parse/index a book just to paint Home.
  auto metadata = makeUniqueNoThrow<BookMetadataCache>(cache);
  if (!metadata) {
    LOG_ERR("HOME", "Cannot allocate chapter metadata");
    return {};
  }
  if (!metadata->load() || progress.spineIndex >= metadata->getSpineCount()) return {};
  const int tocIndex = metadata->getSpineEntry(progress.spineIndex).tocIndex;
  std::string title;
  if (tocIndex >= 0 && tocIndex < metadata->getTocCount()) title = metadata->getTocEntry(tocIndex).title;
  if (bookBinSize == 0) return title;
  memo.cachePath = cache;
  memo.spineIndex = progress.spineIndex;
  memo.bookBinSize = bookBinSize;
  memo.title = title;
  return title;
}

}  // namespace RecentBookData
