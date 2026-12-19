#pragma once

// In-memory SD card for SynopsisCache: files are byte vectors keyed by path, opened with
// SdFat's flags (O_RDWR, O_CREAT, O_TRUNC), with an injectable write failure.

#include <fcntl.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct HostFileData {
  std::vector<uint8_t> bytes;
};

inline int hostWritesUntilFailure = -1;  // -1: never fail

class HalFile {
 public:
  HalFile() = default;
  explicit HalFile(std::shared_ptr<HostFileData> data) : data_(std::move(data)) {}

  int read(void* output, const size_t length) {
    if (!data_) return -1;
    const size_t readable = std::min(length, data_->bytes.size() - std::min(cursor_, data_->bytes.size()));
    if (readable > 0) std::copy_n(data_->bytes.data() + cursor_, readable, static_cast<uint8_t*>(output));
    cursor_ += readable;
    return static_cast<int>(readable);
  }
  size_t write(const void* input, const size_t length) {
    if (!data_) return 0;
    if (hostWritesUntilFailure == 0) return 0;
    if (hostWritesUntilFailure > 0) hostWritesUntilFailure--;
    if (cursor_ + length > data_->bytes.size()) data_->bytes.resize(cursor_ + length);
    std::copy_n(static_cast<const uint8_t*>(input), length,
                data_->bytes.begin() + static_cast<std::ptrdiff_t>(cursor_));
    cursor_ += length;
    return length;
  }
  bool seek(const size_t pos) {
    if (!data_) return false;
    // SdFat seeks past the end of a file opened for writing; the next write fills the gap.
    if (pos > data_->bytes.size()) data_->bytes.resize(pos);
    cursor_ = pos;
    return true;
  }
  bool close() {
    data_.reset();
    cursor_ = 0;
    return true;
  }
  size_t fileSize() const { return data_ ? data_->bytes.size() : 0; }
  explicit operator bool() const { return static_cast<bool>(data_); }

 private:
  std::shared_ptr<HostFileData> data_;
  size_t cursor_ = 0;
};

class HalStorage {
 public:
  void reset() { files_.clear(); }
  bool exists(const char* path) const { return files_.contains(path); }
  bool remove(const char* path) { return files_.erase(path) > 0; }
  HalFile open(const char* path, const int flags = O_RDONLY) {
    auto found = files_.find(path);
    if (found == files_.end()) {
      if (!(flags & O_CREAT)) return {};
      found = files_.emplace(path, std::make_shared<HostFileData>()).first;
    }
    if (flags & O_TRUNC) found->second->bytes.clear();
    return HalFile(found->second);
  }
  std::vector<uint8_t>* bytes(const std::string& path) {
    const auto found = files_.find(path);
    return found == files_.end() ? nullptr : &found->second->bytes;
  }

 private:
  std::unordered_map<std::string, std::shared_ptr<HostFileData>> files_;
};

inline HalStorage Storage;
