#pragma once

#include <Print.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using oflag_t = uint8_t;
inline constexpr oflag_t O_RDONLY = 0;
inline constexpr oflag_t O_RDWR = 1;
inline constexpr oflag_t O_CREAT = 2;

struct HostFileData {
  std::vector<uint8_t> bytes;
  size_t reads = 0;
  size_t seeks = 0;
  size_t failAt = std::numeric_limits<size_t>::max();
  // Reads after this many return nothing, as a card read error would.
  size_t failReadsAfter = std::numeric_limits<size_t>::max();
  size_t failSeekTo = std::numeric_limits<size_t>::max();
  bool failSync = false;
  bool failClose = false;  // reported once the file is closed, as SdFat does
};

class HalFile : public Print {
 public:
  HalFile() = default;
  explicit HalFile(std::shared_ptr<HostFileData> data) : data_(std::move(data)) {}

  void flush() {}
  size_t size() const { return data_ ? data_->bytes.size() : 0; }
  size_t fileSize() const { return size(); }
  int available() const { return data_ ? static_cast<int>(data_->bytes.size() - cursor_) : 0; }
  size_t position() const { return cursor_; }

  int read(void* output, const size_t length) {
    if (!data_) return 0;
    if (data_->reads >= data_->failReadsAfter) return -1;
    ++data_->reads;
    const size_t readable = std::min(length, data_->bytes.size() - std::min(cursor_, data_->bytes.size()));
    if (readable > 0) std::copy_n(data_->bytes.data() + cursor_, readable, static_cast<uint8_t*>(output));
    cursor_ += readable;
    return static_cast<int>(readable);
  }

  bool seek(const size_t position) {
    if (!data_ || position > data_->bytes.size() || position == data_->failSeekTo) return false;
    ++data_->seeks;
    cursor_ = position;
    return true;
  }
  bool seekSet(const size_t position) { return seek(position); }

  size_t write(const uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* input, const size_t length) override {
    if (!data_ || cursor_ >= data_->failAt) return 0;
    const size_t writable = std::min(length, data_->failAt - cursor_);
    if (cursor_ + writable > data_->bytes.size()) data_->bytes.resize(cursor_ + writable);
    if (writable > 0) std::copy_n(input, writable, data_->bytes.begin() + static_cast<std::ptrdiff_t>(cursor_));
    cursor_ += writable;
    return writable;
  }
  size_t write(const void* input, const size_t length) { return write(static_cast<const uint8_t*>(input), length); }

  bool sync() const { return data_ && !data_->failSync; }
  bool close() {
    const bool closed = !data_ || !data_->failClose;
    data_.reset();
    cursor_ = 0;
    return closed;
  }
  bool isOpen() const { return static_cast<bool>(data_); }
  explicit operator bool() const { return isOpen(); }

 private:
  std::shared_ptr<HostFileData> data_;
  size_t cursor_ = 0;
};

using FsFile = HalFile;

class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage storage;
    return storage;
  }

  void reset() {
    files_.clear();
    writeOpens = removes = renames = 0;
    failWrite = false;
    failCloses = 0;
    failRenameFrom.clear();
  }
  size_t writeOpens = 0;
  size_t removes = 0;
  size_t renames = 0;
  bool failWrite = false;
  size_t failCloses = 0;  // the next files opened for writing do not close cleanly
  std::string failRenameFrom;
  size_t reads(const std::string& path) const { return files_.at(path)->reads; }
  size_t seeks(const std::string& path) const { return files_.at(path)->seeks; }
  bool mkdir(const char*, bool = true) { return true; }
  bool exists(const char* path) const { return files_.contains(path); }
  bool remove(const char* path) {
    ++removes;
    return files_.erase(path) > 0;
  }
  bool rename(const char* from, const char* to) {
    ++renames;
    if (failRenameFrom == from) {
      failRenameFrom.clear();
      return false;
    }
    const auto found = files_.find(from);
    if (found == files_.end() || files_.contains(to)) return false;
    files_[to] = found->second;
    files_.erase(found);
    return true;
  }

  HalFile open(const char* path, oflag_t flags) {
    if (!files_.contains(path) && (flags & O_CREAT)) files_[path] = std::make_shared<HostFileData>();
    const auto found = files_.find(path);
    if (found != files_.end() && (flags & O_RDWR)) {
      ++writeOpens;
      found->second->failAt = failWrite ? 0 : std::numeric_limits<size_t>::max();
      failWrite = false;
    }
    return found == files_.end() ? HalFile{} : HalFile(found->second);
  }
  bool openFileForRead(const char*, const std::string& path, HalFile& file) {
    file = open(path.c_str(), O_RDONLY);
    return static_cast<bool>(file);
  }
  bool openFileForWrite(const char*, const std::string& path, HalFile& file) {
    ++writeOpens;
    auto data = std::make_shared<HostFileData>();
    if (failWrite) {
      data->failAt = 0;
      failWrite = false;
    }
    if (failCloses > 0) {
      --failCloses;
      data->failClose = true;
    }
    files_[path] = data;
    file = HalFile(std::move(data));
    return true;
  }

  void failWritesAt(const std::string& path, size_t offset) { files_.at(path)->failAt = offset; }
  void failReadsAfter(const std::string& path, size_t reads) { files_.at(path)->failReadsAfter = reads; }
  HostFileData& data(const std::string& path) { return *files_.at(path); }
  const std::vector<uint8_t>& bytes(const std::string& path) const { return files_.at(path)->bytes; }
  void put(const std::string& path, std::vector<uint8_t> bytes) {
    auto data = std::make_shared<HostFileData>();
    data->bytes = std::move(bytes);
    files_[path] = std::move(data);
  }

 private:
  std::unordered_map<std::string, std::shared_ptr<HostFileData>> files_;
};

#define Storage HalStorage::getInstance()
