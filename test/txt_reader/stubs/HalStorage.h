#pragma once

#include <Print.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

// Fault injection, as HalFile::read() on the device: stubFailRead makes the next read() return
// -1 (an SD error), stubShortRead caps it at that many bytes.
inline bool stubFailRead = false;
inline int stubShortRead = -1;

class HalFile : public Print {
  std::string contents_;
  size_t offset_ = 0;

 public:
  void setContents(std::string contents) {
    contents_ = std::move(contents);
    offset_ = 0;
  }
  int available() const { return static_cast<int>(contents_.size() - offset_); }
  size_t size() const { return contents_.size(); }
  int read(void* out, size_t count) {
    if (stubFailRead) return -1;
    count = std::min(count, contents_.size() - offset_);
    if (stubShortRead >= 0) count = std::min(count, static_cast<size_t>(stubShortRead));
    std::memcpy(out, contents_.data() + offset_, count);
    offset_ += count;
    return static_cast<int>(count);
  }
  bool seek(size_t offset) {
    if (offset > contents_.size()) return false;
    offset_ = offset;
    return true;
  }
  bool close() { return true; }
  size_t write(uint8_t) override { return 0; }
  size_t write(const uint8_t*, size_t) { return 0; }
};

using FsFile = HalFile;

class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage instance;
    return instance;
  }
  std::unordered_map<std::string, std::string> files;
  bool exists(const char* path) const { return files.count(path) != 0; }
  bool openFileForRead(const char*, const std::string& path, HalFile& file) {
    auto it = files.find(path);
    if (it == files.end()) return false;
    file.setContents(it->second);
    return true;
  }
  bool openFileForWrite(const char*, const std::string&, HalFile&) { return false; }
  bool mkdir(const char*) { return false; }
  bool remove(const char*) { return false; }
  bool rename(const char*, const char*) { return false; }
  bool removeDir(const char*) { return false; }
};

#define Storage HalStorage::getInstance()
