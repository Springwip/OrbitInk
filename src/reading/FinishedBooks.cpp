#include "FinishedBooks.h"

#include <HalStorage.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cstring>

#include "BookReadingStats.h"
#include "util/StatsStorage.h"

namespace {
constexpr char PREFIX[] = "epub_";
constexpr size_t PREFIX_LENGTH = sizeof(PREFIX) - 1;

bool keyOf(const char* const name, uint64_t& key) {
  if (strncmp(name, PREFIX, PREFIX_LENGTH) != 0) return false;
  const char* digit = name + PREFIX_LENGTH;
  key = 0;
  for (; *digit >= '0' && *digit <= '9'; ++digit) key = key * 10 + static_cast<uint64_t>(*digit - '0');
  return digit > name + PREFIX_LENGTH && *digit == '\0';
}
}  // namespace

void FinishedBooks::read(bool (*const cancelled)()) {
  books.clear();
  complete = false;
  // The name the current format has on this reader. None when the card's owner cannot be read:
  // peekCompleted() then answers, as it would have.
  bool splitRecovery = false;
  const std::string current =
      StatsStorage::bookReadPath(BookReadingStats::currentFile(ORBITINK_DATA_DIR "/epub_"), splitRecovery);
  if (current.empty()) return;
  const std::string slotName = current.substr(current.find_last_of('/') + 1);

  HalFile root = Storage.open(ORBITINK_DATA_DIR);
  if (!root || !root.isDirectory()) return;
  bool named = true;
  for (HalFile entry = root.openNextFile(); entry; entry = root.openNextFile()) {
    if (cancelled != nullptr && cancelled()) return;
    char name[64]{};
    if (!entry.getName(name, sizeof(name))) {
      named = false;
      continue;
    }
    uint64_t key = 0;
    if (!keyOf(name, key) || !entry.isDirectory()) continue;
    const auto finished = BookReadingStats::peekCompletedIn(entry, slotName);
    books.push_back(
        Book{key, finished != BookReadingStats::Finished::Unknown, finished == BookReadingStats::Finished::Yes});
  }
  complete = named && !(root.allocationFailed() || root.iterationFailed());
}

bool FinishedBooks::contains(const std::string& cachePath) const {
  uint64_t key = 0;
  if (keyOf(cachePath.c_str() + cachePath.find_last_of('/') + 1, key)) {
    const auto book = std::find_if(books.begin(), books.end(), [key](const Book& other) { return other.key == key; });
    if (book != books.end() && book->known) return book->finished;
    if (book == books.end() && complete) return false;
  }
  return Storage.exists(cachePath.c_str()) && BookReadingStats::peekCompleted(cachePath);
}
