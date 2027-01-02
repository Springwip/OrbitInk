#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "BookOrbitDownloadIndex.h"
#include "reading/FinishedBooks.h"
#include "util/BookOrbitBookStateRules.h"

/**
 * What this reader knows of the BookOrbit status (reading, finished, abandoned) and rating of
 * the books it holds from BookOrbit (those in the download index, which the device scan fills
 * with the BookOrbit books copied by other means too). One fixed-size record per book, keyed by
 * BookOrbit's book id, in /.orbitink/bookorbit_states.bin (see docs/file-formats.md):
 *
 * - the device's own abandoned mark and rating, with when each changed here (finished stays
 *   the book's statistics flag, as everywhere else in the firmware);
 * - when the finished mark last changed here;
 * - what both sides agreed on at the last sync, which tells a side that moved since;
 * - the book's partial MD5, with the file size it was computed for, so a sync does not read
 *   every book again.
 *
 * The file is read whole for a sync (MAX_BOOKS records of RECORD_SIZE bytes) and for an edit
 * from the book actions; nothing of it stays in RAM. Every caller runs on the main task.
 */
namespace BookOrbitBookStates {

// As many as the download index holds: no book BookOrbit knows is left without its record.
constexpr size_t MAX_BOOKS = BookOrbitDownloadIndex::MAX_ENTRIES;
constexpr size_t RECORD_SIZE = 48;

struct Record {
  int64_t bookId = 0;
  uint32_t hashedSize = 0;  // file size the hash was computed for; 0 = no hash yet
  uint8_t hash[16] = {};
  bool agreedKnown = false;
  bool abandoned = false;  // this reader's abandoned mark
  BookOrbitBookStateRules::Status agreedStatus = BookOrbitBookStateRules::Status::Reading;
  uint8_t agreedRating = 0;
  uint8_t rating = 0;    // this reader's rating, 1-5, 0 = none
  int64_t statusAt = 0;  // when finished or abandoned last changed here; 0 = unknown
  int64_t ratingAt = 0;  // when the rating last changed here; 0 = unknown
};

// Every record; a missing file is an empty list. False on a read failure (out is then empty).
bool load(std::vector<Record>& out);
// Replaces the file (kept atomic by a backup swap). Past MAX_BOOKS, the first records go.
bool save(const std::vector<Record>& records);

// The device's status of a book: finished (its statistics flag), else abandoned, else reading.
// finished, once read, spares a pass over every book the search for each one's statistics.
BookOrbitBookStateRules::Status deviceStatus(const std::string& bookPath, const Record& record,
                                             const FinishedBooks* finished = nullptr);

// From the book actions and the reader, for a book from BookOrbit (no-ops for any other):
// the finished mark changed here, now.
void onFinishedChanged(const std::string& bookPath);
// This reader's abandoned mark and rating. Setting one records when.
bool isAbandoned(const std::string& bookPath);
bool setAbandoned(const std::string& bookPath, bool abandoned);
// The abandoned marks for a page of books: the file is read once, for the first of them, and
// the download index only while some book is abandoned.
class AbandonedBooks {
 public:
  bool contains(const std::string& bookPath);

 private:
  bool loaded = false;
  std::vector<int64_t> bookIds;
};
uint8_t rating(const std::string& bookPath);
bool setRating(const std::string& bookPath, uint8_t rating);
// Whether the book is one BookOrbit knows (in the download index): the actions above apply.
bool isBookOrbitBook(const std::string& bookPath);
// The book's record (an empty one when it has none yet); false for a book BookOrbit does not know.
bool find(const std::string& bookPath, Record& out);

}  // namespace BookOrbitBookStates
