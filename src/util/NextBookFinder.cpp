#include "NextBookFinder.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string_view>

#include "CrossPointSettings.h"
#include "components/OrbitInkFormat.h"

namespace {
constexpr size_t NAME_BUFFER_SIZE = 500;

bool isSupportedBookFile(const std::string_view name) {
  // Formats ReaderActivity can open (bmp is a viewer, not a book, so it is excluded)
  return FsHelpers::hasEpubExtension(name) || FsHelpers::hasTxtExtension(name) || FsHelpers::hasMarkdownExtension(name);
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
    // "My Clippings.txt" and "crash_report.txt" sit at the card root as text files but
    // are the firmware's own, as in the Library and Recents (CrossPoint #4471).
    if (folder == "/" && FsHelpers::isFirmwareWrittenFile("/" + name)) {
      continue;
    }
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

// The book sheet's series line (beta.4): this book's own series and position, and the
// next volume on the card by position alone (the end-of-book offer, NextInSeries.cpp,
// also matches the author and lists editions).
bool NextBookFinder::findSeriesPlace(const std::string& currentBookPath, SeriesPlace& out) {
  out = SeriesPlace{};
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
  uint16_t self = UINT16_MAX;
  for (uint16_t k = 0; k < count; ++k) {
    uint64_t hash = 0;
    if (!index.readRecord(k, record) || !index.readPathHash(record, hash)) return false;
    if (hash != target) continue;
    if (!index.readSeries(record, out.series)) return false;
    // An index without positions (format < 6) still names the series.
    if (!index.readSeriesPosition(record, out.position)) out.position = UINT32_MAX;
    self = k;
    break;
  }
  if (self == UINT16_MAX) return false;
  if (out.series.empty() || out.position == UINT32_MAX) return true;

  // Pass 2: the smallest later position in the same series. Positions are stored as
  // sortable float bits, so they compare as unsigned integers.
  uint16_t best = UINT16_MAX;
  uint32_t bestPosition = UINT32_MAX;
  std::string other;
  for (uint16_t k = 0; k < count; ++k) {
    if (k == self) continue;
    uint32_t candidate = UINT32_MAX;
    if (!index.readRecord(k, record) || !index.readSeriesPosition(record, candidate)) return true;
    if (candidate == UINT32_MAX || candidate <= out.position || candidate >= bestPosition) continue;
    if (!index.readSeries(record, other) || other != out.series) continue;
    best = k;
    bestPosition = candidate;
  }
  if (best == UINT16_MAX || !index.readRecord(best, record) || !index.readPath(record, out.nextPath)) {
    out.nextPath.clear();
    return true;
  }
  if (!Storage.exists(out.nextPath.c_str())) {  // moved since the last scan
    out.nextPath.clear();
    return true;
  }
  out.nextPosition = bestPosition;
  if (!index.readDisplayText(record, out.nextTitle, out.nextAuthor) || out.nextTitle.empty()) {
    out.nextTitle = FsHelpers::extractFolderPath(out.nextPath) == "/"
                        ? out.nextPath.substr(1)
                        : out.nextPath.substr(out.nextPath.rfind('/') + 1);
  }
  LOG_INF("NBF", "Next in series \"%s\": %s", out.series.c_str(), out.nextPath.c_str());
  return true;
}

namespace {
bool readSeriesPosition(const uint32_t bits, float& position) {
  if (bits == library::CLIX_UNKNOWN_SERIES_POSITION) return false;
  // The index stores the float with its sign half flipped so u32 order is numeric order.
  const uint32_t raw = (bits & 0x80000000u) ? (bits ^ 0x80000000u) : ~bits;
  static_assert(sizeof(position) == sizeof(raw), "series position is a 32-bit float");
  memcpy(&position, &raw, sizeof(position));
  return position >= 0.0f && position <= 99999.0f;
}
}  // namespace

int NextBookFinder::wholeSeriesPosition(const uint32_t bits) {
  float position = 0.0f;
  if (!readSeriesPosition(bits, position)) return -1;
  const int whole = static_cast<int>(position);
  return position == static_cast<float>(whole) ? whole : -1;
}

bool NextBookFinder::formatSeriesPosition(const uint32_t bits, char* out, const size_t size) {
  if (size == 0) return false;
  out[0] = '\0';
  float position = 0.0f;
  if (!readSeriesPosition(bits, position)) return false;
  if (position == static_cast<float>(static_cast<int>(position)))
    snprintf(out, size, "%d", static_cast<int>(position));
  else  // One decimal, with the interface language's separator: "Tome 2,5", "Volume 2.5".
    OrbitInkFormat::tenths(static_cast<uint32_t>(position * 10.0f + 0.5f),
                           OrbitInkFormat::decimalSeparator(I18N.getCode()), out, size);
  return true;
}
