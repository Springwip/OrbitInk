#include "NextBookFinder.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <string_view>

#include "CrossPointSettings.h"

namespace {
constexpr size_t NAME_BUFFER_SIZE = 500;

bool isSupportedBookFile(const std::string_view name) {
  // Formats ReaderActivity can open (bmp is a viewer, not a book, so it is excluded)
  return FsHelpers::hasEpubExtension(name) || FsHelpers::hasXtcExtension(name) || FsHelpers::hasTxtExtension(name) ||
         FsHelpers::hasMarkdownExtension(name);
}
}  // namespace

std::vector<std::string> NextBookFinder::findNextBooks(const std::string& currentBookPath, const size_t maxCount) {
  std::vector<std::string> result;
  if (maxCount == 0 || currentBookPath.empty()) {
    return result;
  }

  const std::string folder = FsHelpers::extractFolderPath(currentBookPath);
  const auto lastSlash = currentBookPath.find_last_of('/');
  const std::string currentName =
      lastSlash == std::string::npos ? currentBookPath : currentBookPath.substr(lastSlash + 1);

  auto dir = Storage.open(folder.c_str());
  if (!dir || !dir.isDirectory()) {
    LOG_ERR("NBF", "Cannot open folder: %s", folder.c_str());
    return result;
  }
  dir.rewindDirectory();

  const auto nameBuffer = makeUniqueNoThrow<char[]>(NAME_BUFFER_SIZE);
  if (!nameBuffer) {
    LOG_ERR("NBF", "OOM: %d bytes", static_cast<int>(NAME_BUFFER_SIZE));
    dir.close();
    return result;
  }

  // Heap use is bounded: at most maxCount+1 short filename strings live at once (the
  // file browser holds a whole folder in the same std::string form). A failed
  // allocation here would abort like any STL growth in this codebase; the reserve
  // below makes vector growth a single up-front allocation.
  result.reserve(maxCount + 1);
  const auto less = [](const std::string& a, const std::string& b) { return FsHelpers::naturalLess(a, b); };

  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (file.isDirectory()) {
      continue;
    }
    file.getName(nameBuffer.get(), NAME_BUFFER_SIZE);
    if (!SETTINGS.showHiddenFiles && nameBuffer[0] == '.') {
      continue;
    }
    if (!isSupportedBookFile(nameBuffer.get())) {
      continue;
    }
    std::string name{nameBuffer.get()};
    // Keep only files ordering strictly after the current one; equal names (the book
    // itself, or a case-variant of it) compare "not less" both ways and drop out here.
    if (!FsHelpers::naturalLess(currentName, name)) {
      continue;
    }
    // Bounded insertion sort: keep the maxCount lowest-ordering candidates
    if (result.size() >= maxCount && !less(name, result.back())) {
      continue;
    }
    const auto pos = std::lower_bound(result.begin(), result.end(), name, less);
    result.insert(pos, std::move(name));
    if (result.size() > maxCount) {
      result.pop_back();
    }
  }
  dir.close();

  return result;
}

bool NextBookFinder::findNextInSeries(const std::string& currentBookPath, std::string& outPath, std::string& outTitle) {
  if (currentBookPath.empty() || !Storage.exists(library::libraryIndexPath())) return false;
  // The index as the Library last left it, even when due for a rescan: series and paths
  // are only read, and the result is checked on the card below.
  library::LibraryIndexFile index;
  if (!index.open(library::libraryIndexPath()) && !index.openForReconciliation(library::libraryIndexPath())) {
    return false;
  }
  const uint64_t target = library::clixPathHash(currentBookPath.data(), currentBookPath.size());
  const uint16_t count = index.bookCount();

  // Pass 1: this book's series and position.
  library::ClixRecord record{};
  std::string series;
  uint32_t position = UINT32_MAX;
  uint16_t self = UINT16_MAX;
  for (uint16_t k = 0; k < count; ++k) {
    uint64_t hash = 0;
    if (!index.readRecord(k, record) || !index.readPathHash(record, hash)) return false;
    if (hash != target) continue;
    if (!index.readSeries(record, series) || !index.readSeriesPosition(record, position)) return false;
    self = k;
    break;
  }
  if (self == UINT16_MAX || series.empty() || position == UINT32_MAX) return false;

  // Pass 2: the smallest later position in the same series. Positions are stored as
  // sortable float bits, so they compare as unsigned integers.
  uint16_t best = UINT16_MAX;
  uint32_t bestPosition = UINT32_MAX;
  std::string other;
  for (uint16_t k = 0; k < count; ++k) {
    if (k == self) continue;
    uint32_t candidate = UINT32_MAX;
    if (!index.readRecord(k, record) || !index.readSeriesPosition(record, candidate)) return false;
    if (candidate == UINT32_MAX || candidate <= position || candidate >= bestPosition) continue;
    if (!index.readSeries(record, other) || other != series) continue;
    best = k;
    bestPosition = candidate;
  }
  if (best == UINT16_MAX || !index.readRecord(best, record) || !index.readPath(record, outPath)) return false;
  if (!Storage.exists(outPath.c_str())) return false;  // moved since the last scan
  std::string author;
  if (!index.readDisplayText(record, outTitle, author) || outTitle.empty()) {
    outTitle =
        FsHelpers::extractFolderPath(outPath) == "/" ? outPath.substr(1) : outPath.substr(outPath.rfind('/') + 1);
  }
  LOG_INF("NBF", "Next in series \"%s\": %s", series.c_str(), outPath.c_str());
  return true;
}
