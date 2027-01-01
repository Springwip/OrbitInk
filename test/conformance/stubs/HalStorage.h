#pragma once

#include <Print.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>

// A memory card: files keep what was written and give it back. No fault injection here.
class HalFile : public Print {
 public:
  using Bytes = std::shared_ptr<std::string>;

  void attach(Bytes bytes) {
    bytes_ = std::move(bytes);
    position_ = 0;
  }
  explicit operator bool() const { return bytes_ != nullptr; }
  bool isOpen() const { return bytes_ != nullptr; }
  bool close() {
    bytes_.reset();
    return true;
  }
  size_t size() const { return bytes_ ? bytes_->size() : 0; }
  size_t position() const { return position_; }
  int available() const { return static_cast<int>(size() - position_); }
  bool seek(const size_t offset) {
    if (offset > size()) return false;
    position_ = offset;
    return true;
  }
  bool seekSet(const size_t offset) { return seek(offset); }
  bool seekCur(const int64_t offset) { return seek(position_ + static_cast<size_t>(offset)); }
  int read(void* out, size_t count) {
    count = std::min(count, size() - position_);
    if (count) std::memcpy(out, bytes_->data() + position_, count);
    position_ += count;
    return static_cast<int>(count);
  }
  // Folders are never listed here; FsHelpers.cpp only needs these to compile.
  bool isDirectory() const { return false; }
  bool allocationFailed() const { return false; }
  bool iterationFailed() const { return false; }
  HalFile openNextFile() { return {}; }
  void getName(char*, size_t) const {}
  size_t write(const uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* data, const size_t count) override {
    if (!bytes_) return 0;
    if (bytes_->size() < position_ + count) bytes_->resize(position_ + count);
    std::memcpy(bytes_->data() + position_, data, count);
    position_ += count;
    return count;
  }

 private:
  Bytes bytes_;
  size_t position_ = 0;
};

using FsFile = HalFile;

class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage instance;
    return instance;
  }
  std::map<std::string, HalFile::Bytes> files;

  bool openFileForRead(const char*, const std::string& path, HalFile& file) {
    const auto it = files.find(path);
    if (it == files.end()) return false;
    file.attach(it->second);
    return true;
  }
  bool openFileForWrite(const char*, const std::string& path, HalFile& file) {
    files[path] = std::make_shared<std::string>();
    file.attach(files[path]);
    return true;
  }
  HalFile open(const char*) { return {}; }
  bool exists(const char* path) const { return files.count(path) != 0; }
  bool remove(const char* path) { return files.erase(path) != 0; }
  bool rename(const char* from, const char* to) {
    const auto it = files.find(from);
    if (it == files.end()) return false;
    files[to] = it->second;
    files.erase(from);
    return true;
  }
};

inline void yield() {}

#define Storage HalStorage::getInstance()
