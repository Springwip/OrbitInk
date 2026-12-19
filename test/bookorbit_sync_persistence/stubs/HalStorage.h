#pragma once
// An in-memory card for the BookOrbit sync files, with the failures a real card has: a file
// that will not open, a read that stops early, a write cut short (a power cut).
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

inline constexpr int O_RDONLY = 0;
inline constexpr int O_WRONLY = 1;
inline constexpr int O_RDWR = 2;
inline constexpr int O_CREAT = 0x10;
inline constexpr int O_TRUNC = 0x20;
inline constexpr int O_APPEND = 0x40;

struct CardFaults {
  std::string failOpenPath;       // openFileForRead/open of this path fails
  std::string readErrorPath;      // reads of this path stop...
  size_t readErrorAt = SIZE_MAX;  // ...once the cursor reaches this byte
  long writeBudget = -1;          // bytes written before the power is cut, -1 = no cut
  std::string failRenameFrom;     // a rename from this path fails once
};
inline CardFaults cardFaults;

class HalFile {
 public:
  HalFile() = default;
  HalFile(std::shared_ptr<std::vector<uint8_t>> data, std::string path, bool append)
      : data_(std::move(data)), path_(std::move(path)), cursor_(append ? data_->size() : 0) {}
  int read(void* out, size_t length) {
    if (!data_) return -1;
    size_t end = std::min(data_->size(), cursor_ + length);
    if (path_ == cardFaults.readErrorPath) {
      if (cursor_ >= cardFaults.readErrorAt) return -1;
      end = std::min(end, cardFaults.readErrorAt);
    }
    const size_t n = end > cursor_ ? end - cursor_ : 0;
    if (n) std::memcpy(out, data_->data() + cursor_, n);
    cursor_ += n;
    return static_cast<int>(n);
  }
  size_t write(const void* in, size_t length) {
    if (!data_) return 0;
    if (cardFaults.writeBudget >= 0) {
      length = std::min(length, static_cast<size_t>(cardFaults.writeBudget));
      cardFaults.writeBudget -= static_cast<long>(length);
    }
    if (cursor_ + length > data_->size()) data_->resize(cursor_ + length);
    if (length) std::memcpy(data_->data() + cursor_, in, length);
    cursor_ += length;
    return length;
  }
  bool seek(size_t offset) {
    if (!data_ || offset > data_->size()) return false;
    cursor_ = offset;
    return true;
  }
  size_t fileSize() { return data_ ? data_->size() : 0; }
  bool sync() { return data_ && cardFaults.writeBudget != 0; }
  bool close() {
    data_.reset();
    return true;
  }
  bool isOpen() const { return bool(data_); }
  explicit operator bool() const { return bool(data_); }

 private:
  std::shared_ptr<std::vector<uint8_t>> data_;
  std::string path_;
  size_t cursor_ = 0;
};
using FsFile = HalFile;

class HalStorage {
 public:
  void reset() {
    files.clear();
    cardFaults = {};
  }
  bool exists(const char* path) const { return files.count(path) != 0; }
  bool remove(const char* path) { return files.erase(path) != 0; }
  bool rename(const char* from, const char* to) {
    if (cardFaults.failRenameFrom == from) {
      cardFaults.failRenameFrom.clear();
      return false;
    }
    if (!exists(from) || exists(to)) return false;
    files[to] = files[from];
    files.erase(from);
    return true;
  }
  HalFile open(const char* path, int flags) {
    if (cardFaults.failOpenPath == path) return {};
    if (!exists(path)) {
      if (!(flags & O_CREAT)) return {};
      files[path] = std::make_shared<std::vector<uint8_t>>();
    }
    if (flags & O_TRUNC) files[path]->clear();
    return HalFile(files[path], path, (flags & O_APPEND) != 0);
  }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    if (cardFaults.failOpenPath == path || !exists(path)) return false;
    file = HalFile(files[path], path, false);
    return true;
  }
  bool openFileForRead(const char* tag, const std::string& path, HalFile& file) {
    return openFileForRead(tag, path.c_str(), file);
  }
  bool openFileForWrite(const char*, const char* path, HalFile& file) {
    files[path] = std::make_shared<std::vector<uint8_t>>();
    file = HalFile(files[path], path, false);
    return true;
  }
  bool openFileForWrite(const char* tag, const std::string& path, HalFile& file) {
    return openFileForWrite(tag, path.c_str(), file);
  }
  std::map<std::string, std::shared_ptr<std::vector<uint8_t>>> files;
};
inline HalStorage Storage;
