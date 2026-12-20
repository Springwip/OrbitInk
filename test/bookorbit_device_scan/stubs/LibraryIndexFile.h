#pragma once
// The Library index, as a list of books the test fills, with injectable read failures.
#include <cstdint>
#include <set>
#include <string>
#include <vector>
namespace library {
struct ClixRecord {
  uint32_t nameOff = 0;  // the book's ordinal
  uint32_t fileSize = 0;
  uint16_t firstSeen = 0;
};
struct ClixHeader {
  uint8_t metadataEnabled = 1;
  uint16_t nextFirstSeen = 0;
};
struct IndexedBook {
  std::string path, title, author;
  uint32_t size = 0;
  uint16_t firstSeen = 0;
};
inline std::vector<IndexedBook> indexedBooks;
inline uint16_t indexNextFirstSeen = 0;
// Ordinals whose record, path or title cannot be read (until the test clears them).
inline std::set<uint16_t> failRecord, failPath, failDisplayText;
class LibraryIndexFile {
 public:
  static constexpr uint16_t FOLDER_CHECKPOINT_COUNT = 128;
  bool open(const char*) {
    head.nextFirstSeen = indexNextFirstSeen;
    return true;
  }
  void close() {}
  const ClixHeader& header() const { return head; }
  uint16_t bookCount() const { return static_cast<uint16_t>(indexedBooks.size()); }
  bool readRecord(uint16_t ordinal, ClixRecord& out) {
    if (ordinal >= indexedBooks.size() || failRecord.count(ordinal)) return false;
    out = ClixRecord{ordinal, indexedBooks[ordinal].size, indexedBooks[ordinal].firstSeen};
    return true;
  }
  bool buildFolderCheckpoints(uint32_t*, uint16_t& stride) {
    stride = 1;
    return true;
  }
  bool readPath(const ClixRecord& record, std::string& out, const uint32_t*, uint16_t) {
    if (failPath.count(static_cast<uint16_t>(record.nameOff))) return false;
    out = indexedBooks[record.nameOff].path;
    return true;
  }
  bool readDisplayText(const ClixRecord& record, std::string& title, std::string& author) {
    if (failDisplayText.count(static_cast<uint16_t>(record.nameOff))) return false;
    title = indexedBooks[record.nameOff].title;
    author = indexedBooks[record.nameOff].author;
    return true;
  }

 private:
  ClixHeader head;
};
}  // namespace library
