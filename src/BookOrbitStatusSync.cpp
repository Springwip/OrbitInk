#include "BookOrbitStatusSync.h"

#include <Arduino.h>
#include <BookOrbitCredentialStore.h>
#include <BookOrbitSyncClient.h>
#include <HalStorage.h>
#include <Logging.h>
#include <strings.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "BookOrbitBookStates.h"
#include "BookOrbitDownloadIndex.h"
#include "CrossPointSettings.h"
#include "activities/home/BookActions.h"
#include "util/BookContentId.h"

namespace {

using BookOrbitBookStateRules::Action;
using BookOrbitBookStateRules::Status;
using BookOrbitBookStates::Record;

constexpr size_t HASH_HEX = 32;

struct Entry {
  int64_t bookId;
  char hash[HASH_HEX + 1];
  Status device;  // the book's status here when prepare() looked
};

// Between the two halves, which run in the same boot: 48 bytes a book.
std::vector<Entry> work;

void toHex(const uint8_t in[16], char out[HASH_HEX + 1]) {
  static constexpr char DIGITS[] = "0123456789abcdef";
  for (size_t i = 0; i < 16; i++) {
    out[i * 2] = DIGITS[in[i] >> 4];
    out[i * 2 + 1] = DIGITS[in[i] & 0x0f];
  }
  out[HASH_HEX] = '\0';
}

bool fromHex(const std::string& text, uint8_t out[16]) {
  if (text.size() != HASH_HEX) return false;
  for (size_t i = 0; i < 16; i++) {
    uint8_t byte = 0;
    for (size_t j = 0; j < 2; j++) {
      const char c = text[i * 2 + j];
      const uint8_t nibble = c >= '0' && c <= '9'   ? c - '0'
                             : c >= 'a' && c <= 'f' ? c - 'a' + 10
                             : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                    : 0xff;
      if (nibble == 0xff) return false;
      byte = static_cast<uint8_t>((byte << 4) | nibble);
    }
    out[i] = byte;
  }
  return true;
}

uint32_t fileSizeOf(const std::string& path) {
  FsFile file;
  if (!Storage.openFileForRead("BOST", path, file)) return 0;
  const uint32_t size = static_cast<uint32_t>(file.fileSize());
  file.close();
  return size;
}

Record& recordFor(std::vector<Record>& records, const int64_t bookId) {
  for (Record& record : records) {
    if (record.bookId == bookId) return record;
  }
  records.push_back(Record{});
  records.back().bookId = bookId;
  return records.back();
}

struct Preparing {
  std::vector<Record>* records;
  bool (*cancelled)();
  size_t newHashes = 0;
  bool recordsChanged = false;
};

void prepareBook(const int64_t bookId, const std::string& path, void* context) {
  auto& preparing = *static_cast<Preparing*>(context);
  if (work.size() >= BookOrbitBookStates::MAX_BOOKS) return;
  if (preparing.cancelled != nullptr && preparing.cancelled()) return;
  Record& record = recordFor(*preparing.records, bookId);
  const uint32_t size = fileSizeOf(path);
  if (size == 0) return;
  if (record.hashedSize != size) {
    // Hashing reads a dozen small pieces of the file: bounded per pass, kept in the record.
    if (preparing.newHashes >= BookOrbitStatusSync::MAX_NEW_HASHES) return;
    preparing.newHashes++;
    const std::string hash = BookContentId::contentHash(path);
    if (!fromHex(hash, record.hash)) return;
    record.hashedSize = size;
    preparing.recordsChanged = true;
  }
  Entry entry{};
  entry.bookId = bookId;
  toHex(record.hash, entry.hash);
  entry.device = BookOrbitBookStates::deviceStatus(path, record);
  work.push_back(entry);
}

struct Answer {
  bool answered = false;
  BookOrbitBookStateRules::Server server;
};

struct Answers {
  const Entry* entries;
  size_t count;
  Answer* answers;
};

void takeAnswer(const BookOrbitSyncClient::BookState& state, void* context) {
  auto& batch = *static_cast<Answers*>(context);
  for (size_t i = 0; i < batch.count; i++) {
    if (strcasecmp(batch.entries[i].hash, state.hash) != 0) continue;
    Answer& answer = batch.answers[i];
    answer.answered = true;
    answer.server.statusSet = state.status[0] != '\0';
    answer.server.value.status = BookOrbitBookStateRules::fromDeviceStatus(state.status);
    answer.server.value.statusAt = BookOrbitBookStateRules::parseIsoUtc(state.statusUpdatedAt);
    answer.server.ratingSet = state.rating != 0;
    answer.server.value.rating = state.rating;
    answer.server.value.ratingAt = BookOrbitBookStateRules::parseIsoUtc(state.ratingUpdatedAt);
    return;
  }
}

bool serverUnreachable(const BookOrbitSyncClient::Error error) {
  return error == BookOrbitSyncClient::NETWORK_ERROR || error == BookOrbitSyncClient::AUTH_FAILED ||
         error == BookOrbitSyncClient::NO_CREDENTIALS || error == BookOrbitSyncClient::LOW_MEMORY;
}

// Applies BookOrbit's status here: finished is the book's statistics flag, abandoned is the record's.
bool applyStatus(const int64_t bookId, const Status status, const int64_t at, Record& record) {
  std::string path;
  if (!BookOrbitDownloadIndex::lookup(bookId, path)) return false;
  if (!BookActions::applyCompletedFromBookOrbit(path, status == Status::Complete, at)) return false;
  record.abandoned = status == Status::Abandoned;
  LOG_INF("BookOrbit", "Book states: BookOrbit's status %u applied to %s", static_cast<unsigned>(status), path.c_str());
  return true;
}

// Settles one book; false when the server can no longer be reached.
bool settle(const Entry& entry, const BookOrbitBookStateRules::Server& server, Record& record,
            BookOrbitStatusSync::Summary& summary) {
  const BookOrbitBookStateRules::Side device{entry.device, record.statusAt, record.rating, record.ratingAt};
  const BookOrbitBookStateRules::Agreed agreed{record.agreedKnown, record.agreedStatus, record.agreedRating};
  const Action statusAction = BookOrbitBookStateRules::decideStatus(device, server, agreed);
  const Action ratingAction = BookOrbitBookStateRules::decideRating(device, server, agreed);

  bool statusSettled = true;
  bool ratingSettled = true;
  Status status = device.status;
  uint8_t rating = device.rating;
  bool sent = false;
  bool applied = false;
  BookOrbitSyncClient::Error error = BookOrbitSyncClient::OK;

  if (statusAction == Action::PushToServer) {
    error = BookOrbitSyncClient::setReadStatus(entry.bookId, BookOrbitBookStateRules::toReadStatus(device.status));
    statusSettled = error == BookOrbitSyncClient::OK;
    sent = statusSettled;
    LOG_INF("BookOrbit", "Book states: status of book %lld sent (%s, http %d)", static_cast<long long>(entry.bookId),
            BookOrbitBookStateRules::toReadStatus(device.status), BookOrbitSyncClient::lastHttpCode);
  } else if (statusAction == Action::ApplyToDevice) {
    statusSettled = applyStatus(entry.bookId, server.value.status, server.value.statusAt, record);
    if (statusSettled) {
      status = server.value.status;
      record.statusAt = server.value.statusAt;
      applied = true;
    }
  }
  if (serverUnreachable(error)) return false;

  if (ratingAction == Action::PushToServer) {
    error = BookOrbitSyncClient::setRating(entry.bookId, device.rating);
    ratingSettled = error == BookOrbitSyncClient::OK;
    sent = sent || ratingSettled;
    LOG_INF("BookOrbit", "Book states: rating of book %lld sent (%u, http %d)", static_cast<long long>(entry.bookId),
            static_cast<unsigned>(device.rating), BookOrbitSyncClient::lastHttpCode);
  } else if (ratingAction == Action::ApplyToDevice) {
    rating = server.ratingSet ? server.value.rating : 0;
    record.rating = rating;
    record.ratingAt = server.value.ratingAt;
    applied = true;
  }
  if (serverUnreachable(error)) return false;

  // The agreement is recorded once both are settled: until then, the next pass decides again.
  if (statusSettled && ratingSettled) {
    record.agreedKnown = true;
    record.agreedStatus = status;
    record.agreedRating = rating;
  }
  if (applied) summary.applied++;
  if (sent) summary.sent++;
  return true;
}

}  // namespace

void BookOrbitStatusSync::prepare(bool (*cancelled)()) {
  std::vector<Entry>().swap(work);
  if (!BOOKORBIT_STORE.hasCredentials()) return;
  const unsigned long startMs = millis();
  std::vector<Record> records;
  if (!BookOrbitBookStates::load(records)) return;
  Preparing preparing{&records, cancelled};
  BookOrbitDownloadIndex::forEachExisting(prepareBook, &preparing);
  if (preparing.recordsChanged) BookOrbitBookStates::save(records);
  LOG_INF("BookOrbit", "Book states prepared: %u books, %u hashed (%lu ms)", static_cast<unsigned>(work.size()),
          static_cast<unsigned>(preparing.newHashes), millis() - startMs);
}

BookOrbitStatusSync::Summary BookOrbitStatusSync::run(bool (*cancelled)()) {
  Summary summary;
  std::vector<Entry> books;
  books.swap(work);
  if (books.empty()) return summary;
  const unsigned long startMs = millis();
  std::vector<Record> records;
  if (!BookOrbitBookStates::load(records)) {
    summary.failed = true;
    return summary;
  }
  const std::string deviceModel = SETTINGS.getEffectiveDeviceName();
  std::vector<Answer> answers;
  answers.reserve(BATCH);
  bool changed = false;
  for (size_t start = 0; start < books.size() && !summary.failed; start += BATCH) {
    if (cancelled != nullptr && cancelled()) break;
    const size_t count = std::min(BATCH, books.size() - start);
    const char* hashes[BATCH];
    for (size_t i = 0; i < count; i++) hashes[i] = books[start + i].hash;
    answers.assign(count, Answer{});
    Answers batch{&books[start], count, answers.data()};
    const auto error = BookOrbitSyncClient::fetchBookStates(deviceModel, hashes, count, takeAnswer, &batch);
    if (error != BookOrbitSyncClient::OK) {
      LOG_ERR("BookOrbit", "Book states not read (error %d, http %d)", static_cast<int>(error),
              BookOrbitSyncClient::lastHttpCode);
      if (serverUnreachable(error)) summary.failed = true;
      continue;
    }
    for (size_t i = 0; i < count; i++) {
      if (!answers[i].answered) continue;
      if (cancelled != nullptr && cancelled()) break;
      changed = true;
      if (!settle(books[start + i], answers[i].server, recordFor(records, books[start + i].bookId), summary)) {
        summary.failed = true;
        break;
      }
    }
  }
  if (changed) BookOrbitBookStates::save(records);
  LOG_INF("BookOrbit", "Book states: %u books, %u applied here, %u sent%s (%lu ms)",
          static_cast<unsigned>(books.size()), static_cast<unsigned>(summary.applied),
          static_cast<unsigned>(summary.sent), summary.failed ? ", failed" : "", millis() - startMs);
  return summary;
}
