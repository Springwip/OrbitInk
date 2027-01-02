#include "BookOrbitBookStates.h"

#include <BookOrbitCredentialStore.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <StoragePaths.h>
#include <TrustedTime.h>
#include <uzlib.h>

#include <algorithm>
#include <cstring>

#include "BookOrbitDownloadIndex.h"
#include "reading/BookReadingStats.h"

namespace {

constexpr char FILE_PATH[] = ORBITINK_DATA_DIR "/bookorbit_states.bin";
constexpr char MAGIC[4] = {'B', 'O', 'S', '1'};
constexpr size_t HEADER_SIZE = 12;  // magic + server URL CRC + record count
constexpr uint8_t FLAG_AGREED = 1u << 0;
constexpr uint8_t FLAG_ABANDONED = 1u << 1;

using BookOrbitBookStateRules::Status;
using BookOrbitBookStates::Record;
using BookOrbitBookStates::RECORD_SIZE;

// Book ids belong to one server: records kept for another URL are dropped.
uint32_t serverCrc() {
  const std::string& url = BOOKORBIT_STORE.getServerUrl();
  return uzlib_crc32(url.data(), static_cast<unsigned int>(url.size()), 0);
}

template <typename T>
void put(uint8_t*& at, const T value) {
  memcpy(at, &value, sizeof(T));
  at += sizeof(T);
}

template <typename T>
T take(const uint8_t*& at) {
  T value;
  memcpy(&value, at, sizeof(T));
  at += sizeof(T);
  return value;
}

void encode(const Record& record, uint8_t out[RECORD_SIZE]) {
  uint8_t* at = out;
  put(at, record.bookId);
  put(at, record.hashedSize);
  memcpy(at, record.hash, sizeof(record.hash));
  at += sizeof(record.hash);
  put(at, static_cast<uint8_t>((record.agreedKnown ? FLAG_AGREED : 0) | (record.abandoned ? FLAG_ABANDONED : 0)));
  put(at, static_cast<uint8_t>(record.agreedStatus));
  put(at, record.agreedRating);
  put(at, record.rating);
  put(at, record.statusAt);
  put(at, record.ratingAt);
}

bool decode(const uint8_t in[RECORD_SIZE], Record& record) {
  const uint8_t* at = in;
  record.bookId = take<int64_t>(at);
  record.hashedSize = take<uint32_t>(at);
  memcpy(record.hash, at, sizeof(record.hash));
  at += sizeof(record.hash);
  const uint8_t flags = take<uint8_t>(at);
  record.agreedKnown = (flags & FLAG_AGREED) != 0;
  record.abandoned = (flags & FLAG_ABANDONED) != 0;
  const uint8_t status = take<uint8_t>(at);
  record.agreedStatus =
      status <= static_cast<uint8_t>(Status::Abandoned) ? static_cast<Status>(status) : Status::Reading;
  record.agreedRating = take<uint8_t>(at);
  record.rating = take<uint8_t>(at);
  record.statusAt = take<int64_t>(at);
  record.ratingAt = take<int64_t>(at);
  if (record.agreedRating > 5) record.agreedRating = 0;
  if (record.rating > 5) record.rating = 0;
  return record.bookId > 0;
}

// One book's record, read, changed by edit, and written back.
template <typename Edit>
bool editBook(const std::string& bookPath, Edit edit) {
  int64_t bookId = 0;
  if (!BookOrbitDownloadIndex::bookIdForPath(bookPath, bookId)) return false;
  std::vector<Record> records;
  if (!BookOrbitBookStates::load(records)) return false;
  Record* found = nullptr;
  for (Record& record : records) {
    if (record.bookId == bookId) found = &record;
  }
  if (found == nullptr) {
    records.push_back(Record{});
    found = &records.back();
    found->bookId = bookId;
  }
  edit(*found);
  return BookOrbitBookStates::save(records);
}

template <typename Read>
auto readBook(const std::string& bookPath, Read read) -> decltype(read(Record{})) {
  int64_t bookId = 0;
  std::vector<Record> records;
  if (BookOrbitDownloadIndex::bookIdForPath(bookPath, bookId) && BookOrbitBookStates::load(records)) {
    for (const Record& record : records) {
      if (record.bookId == bookId) return read(record);
    }
  }
  return read(Record{});
}

}  // namespace

bool BookOrbitBookStates::load(std::vector<Record>& out) {
  out.clear();
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  if (!Storage.exists(FILE_PATH)) return true;  // none yet
  FsFile file;
  if (!Storage.openFileForRead("BOST", FILE_PATH, file)) return false;
  char magic[sizeof(MAGIC)] = {};
  uint32_t crc = 0;
  uint32_t count = 0;
  if (file.read(magic, sizeof(magic)) != static_cast<int>(sizeof(magic)) || memcmp(magic, MAGIC, sizeof(MAGIC)) != 0 ||
      file.read(&crc, sizeof(crc)) != static_cast<int>(sizeof(crc)) ||
      file.read(&count, sizeof(count)) != static_cast<int>(sizeof(count))) {
    file.close();
    LOG_ERR("BOST", "Discarding unreadable book states");
    return true;
  }
  if (crc != serverCrc()) {
    file.close();
    LOG_INF("BOST", "Discarding book states recorded for another server URL");
    return true;
  }
  if (count > MAX_BOOKS) count = MAX_BOOKS;
  out.reserve(count);
  uint8_t bytes[RECORD_SIZE];
  for (uint32_t i = 0; i < count; i++) {
    if (file.read(bytes, RECORD_SIZE) != static_cast<int>(RECORD_SIZE)) {
      LOG_ERR("BOST", "Book states truncated at record %u of %u", static_cast<unsigned>(i),
              static_cast<unsigned>(count));
      break;
    }
    Record record;
    if (decode(bytes, record)) out.push_back(record);
  }
  file.close();
  return true;
}

bool BookOrbitBookStates::save(const std::vector<Record>& records) {
  const size_t skip = records.size() > MAX_BOOKS ? records.size() - MAX_BOOKS : 0;
  const uint32_t count = static_cast<uint32_t>(records.size() - skip);
  if (skip > 0) LOG_ERR("BOST", "Too many book states; dropping the %u oldest", static_cast<unsigned>(skip));
  // At most 96 KB (MAX_BOOKS records), written in one go by the swap.
  const size_t length = HEADER_SIZE + count * RECORD_SIZE;
  auto data = makeUniqueNoThrow<uint8_t[]>(length);
  if (!data) {
    LOG_ERR("BOST", "Out of memory saving %u book states", static_cast<unsigned>(count));
    return false;
  }
  memcpy(data.get(), MAGIC, sizeof(MAGIC));
  const uint32_t crc = serverCrc();
  memcpy(data.get() + sizeof(MAGIC), &crc, sizeof(crc));
  memcpy(data.get() + sizeof(MAGIC) + sizeof(crc), &count, sizeof(count));
  for (uint32_t i = 0; i < count; i++) encode(records[skip + i], data.get() + HEADER_SIZE + i * RECORD_SIZE);
  return OwnedFileSwap::save("BOST", FILE_PATH, data.get(), length);
}

Status BookOrbitBookStates::deviceStatus(const std::string& bookPath, const Record& record,
                                         const FinishedBooks* const finished) {
  if (FsHelpers::hasEpubExtension(bookPath)) {
    const std::string cachePath = Epub::cachePathForFilePath(bookPath, ORBITINK_DATA_DIR);
    const bool complete = finished != nullptr
                              ? finished->contains(cachePath)
                              : Storage.exists(cachePath.c_str()) && BookReadingStats::peekCompleted(cachePath);
    if (complete) return Status::Complete;
  }
  return record.abandoned ? Status::Abandoned : Status::Reading;
}

void BookOrbitBookStates::onFinishedChanged(const std::string& bookPath) {
  const int64_t now = trustedtime::trustedNow();
  editBook(bookPath, [now](Record& record) {
    record.statusAt = now;
    // Finished and abandoned exclude each other: a finished book is no longer abandoned.
    record.abandoned = false;
  });
}

bool BookOrbitBookStates::isAbandoned(const std::string& bookPath) {
  return readBook(bookPath, [](const Record& record) { return record.abandoned; });
}

bool BookOrbitBookStates::setAbandoned(const std::string& bookPath, const bool abandoned) {
  const int64_t now = trustedtime::trustedNow();
  return editBook(bookPath, [abandoned, now](Record& record) {
    record.abandoned = abandoned;
    record.statusAt = now;
  });
}

bool BookOrbitBookStates::AbandonedBooks::contains(const std::string& bookPath) {
  if (!loaded) {
    loaded = true;
    std::vector<Record> records;
    load(records);  // empty when unreadable
    for (const Record& record : records) {
      if (record.abandoned) bookIds.push_back(record.bookId);
    }
  }
  int64_t bookId = 0;
  return !bookIds.empty() && BookOrbitDownloadIndex::bookIdForPath(bookPath, bookId) &&
         std::find(bookIds.begin(), bookIds.end(), bookId) != bookIds.end();
}

uint8_t BookOrbitBookStates::rating(const std::string& bookPath) {
  return readBook(bookPath, [](const Record& record) { return record.rating; });
}

bool BookOrbitBookStates::setRating(const std::string& bookPath, const uint8_t rating) {
  if (rating > 5) return false;
  const int64_t now = trustedtime::trustedNow();
  return editBook(bookPath, [rating, now](Record& record) {
    record.rating = rating;
    record.ratingAt = now;
  });
}

bool BookOrbitBookStates::isBookOrbitBook(const std::string& bookPath) {
  int64_t bookId = 0;
  return BookOrbitDownloadIndex::bookIdForPath(bookPath, bookId);
}

bool BookOrbitBookStates::find(const std::string& bookPath, Record& out) {
  out = Record{};
  if (!BookOrbitDownloadIndex::bookIdForPath(bookPath, out.bookId)) return false;
  std::vector<Record> records;
  if (!load(records)) return true;
  for (const Record& record : records) {
    if (record.bookId == out.bookId) out = record;
  }
  return true;
}
