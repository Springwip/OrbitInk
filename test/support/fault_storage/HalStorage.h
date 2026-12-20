#pragma once

// A shared in-memory SD card for host tests, with the faults a real card shows. Tests that
// need a HalStorage stub can put this folder first on their include path instead of writing
// another one (42 stubs existed in December 2026, 27 of them with their own faults).
//
// Behaves like SdFat where it matters: rename refuses to overwrite, mkdir refuses an existing
// folder, a file opened for write is truncated, a short write leaves what fitted.
//
// Faults (all reset by Storage.reset()):
//   failOpenRead / failOpenWrite   open refused for a path (file present or not)
//   readErrorAt[path] = N          reads of that path fail once N bytes have been read
//   cardFreeBytes                  bytes left on the card; writes beyond are short (full card)
//   failSync / failClose           sync()/close() report failure for a path (data is kept)
//   failRename / failRemove        rename (from that path) / remove refused
//   powerCutAfter = N              after N more mutating operations, every later one is lost
//                                  (an interruption between two steps of a save)

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fault_storage {
struct Data {
  std::vector<uint8_t> bytes;
};

struct Card {
  std::map<std::string, std::shared_ptr<Data>> files;
  std::set<std::string> folders;
  std::set<std::string> failOpenRead, failOpenWrite, failSync, failClose, failRename, failRemove;
  std::map<std::string, size_t> readErrorAt;
  long long cardFreeBytes = -1;  // -1: unlimited
  long powerCutAfter = -1;       // -1: never
  size_t opens = 0, reads = 0, writes = 0, renames = 0, removes = 0;
  std::vector<std::string> writeOpens;  // every path opened for writing, in order

  // A mutating step: false once the power is "cut".
  bool step() {
    if (powerCutAfter == 0) return false;
    if (powerCutAfter > 0) --powerCutAfter;
    return true;
  }
};

inline Card& card() {
  static Card instance;
  return instance;
}
}  // namespace fault_storage

class HalFile {
 public:
  // Directory walks are not simulated; the type lets directory-walking headers compile.
  struct DirectoryPosition {
    size_t offset = 0;
  };
  DirectoryPosition directoryPosition() const { return {cursor_}; }
  bool seekDirectoryPosition(const DirectoryPosition& position) { return seek(position.offset); }

  HalFile() = default;
  HalFile(std::string path, std::shared_ptr<fault_storage::Data> data, const bool writable)
      : path_(std::move(path)), data_(std::move(data)), writable_(writable) {}

  int read(void* output, const size_t length) {
    if (!data_) return -1;
    auto& c = fault_storage::card();
    ++c.reads;
    size_t limit = data_->bytes.size();
    const auto error = c.readErrorAt.find(path_);
    if (error != c.readErrorAt.end()) {
      if (cursor_ >= error->second) return -1;
      limit = std::min(limit, error->second);
    }
    const size_t readable = std::min(length, limit - std::min(cursor_, limit));
    if (readable > 0) std::copy_n(data_->bytes.data() + cursor_, readable, static_cast<uint8_t*>(output));
    cursor_ += readable;
    return static_cast<int>(readable);
  }
  int read() {
    uint8_t byte = 0;
    return read(&byte, 1) == 1 ? byte : -1;
  }
  size_t write(const void* input, size_t length) {
    if (!data_ || !writable_) return 0;
    auto& c = fault_storage::card();
    ++c.writes;
    if (!c.step()) return 0;
    if (c.cardFreeBytes >= 0) {
      const size_t growth = cursor_ + length > data_->bytes.size() ? cursor_ + length - data_->bytes.size() : 0;
      if (growth > static_cast<size_t>(c.cardFreeBytes)) {
        length -= growth - static_cast<size_t>(c.cardFreeBytes);
      }
      c.cardFreeBytes -=
          static_cast<long long>(cursor_ + length > data_->bytes.size() ? cursor_ + length - data_->bytes.size() : 0);
    }
    if (cursor_ + length > data_->bytes.size()) data_->bytes.resize(cursor_ + length);
    std::copy_n(static_cast<const uint8_t*>(input), length,
                data_->bytes.begin() + static_cast<std::ptrdiff_t>(cursor_));
    cursor_ += length;
    return length;
  }
  size_t write(const uint8_t byte) { return write(&byte, 1); }
  bool seek(const size_t position) {
    if (!data_ || position > data_->bytes.size()) return false;
    cursor_ = position;
    return true;
  }
  bool seekSet(const size_t position) { return seek(position); }
  bool seekCur(const int64_t offset) {
    const int64_t target = static_cast<int64_t>(cursor_) + offset;
    return target >= 0 && seek(static_cast<size_t>(target));
  }
  size_t position() const { return cursor_; }
  size_t size() const { return data_ ? data_->bytes.size() : 0; }
  size_t fileSize() const { return size(); }
  int available() const {
    return data_ ? static_cast<int>(data_->bytes.size() - std::min(cursor_, data_->bytes.size())) : 0;
  }
  bool sync() { return data_ && !fault_storage::card().failSync.count(path_); }
  void flush() {}
  bool close() {
    const bool ok = !data_ || !fault_storage::card().failClose.count(path_);
    data_.reset();
    cursor_ = 0;
    return ok;
  }
  bool isOpen() const { return static_cast<bool>(data_); }
  explicit operator bool() const { return static_cast<bool>(data_); }

 private:
  std::string path_;
  std::shared_ptr<fault_storage::Data> data_;
  bool writable_ = false;
  size_t cursor_ = 0;
};

using FsFile = HalFile;

#ifndef O_RDONLY
#define O_RDONLY 0x00
#define O_WRONLY 0x01
#define O_RDWR 0x02
#define O_CREAT 0x40
#define O_TRUNC 0x200
#endif

class HalStorage {
 public:
  void reset() { fault_storage::card() = fault_storage::Card{}; }

  bool ready() const { return true; }
  bool exists(const char* path) const {
    const auto& c = fault_storage::card();
    return c.files.count(path) > 0 || c.folders.count(path) > 0;
  }
  bool remove(const char* path) {
    auto& c = fault_storage::card();
    ++c.removes;
    if (c.failRemove.count(path) || !c.step()) return false;
    return c.files.erase(path) > 0;
  }
  bool rename(const char* from, const char* to) {
    auto& c = fault_storage::card();
    ++c.renames;
    if (c.failRename.count(from) || !c.step()) return false;
    const auto source = c.files.find(from);
    if (source == c.files.end() || c.files.count(to)) return false;
    c.files[to] = source->second;
    c.files.erase(source);
    return true;
  }
  bool mkdir(const char* path) {
    auto& c = fault_storage::card();
    if (exists(path) || !c.step()) return false;
    c.folders.insert(path);
    return true;
  }
  bool removeDir(const char* path) {
    auto& c = fault_storage::card();
    if (!c.step()) return false;
    const std::string prefix = std::string(path) + "/";
    for (auto it = c.files.begin(); it != c.files.end();) {
      it = it->first.compare(0, prefix.size(), prefix) == 0 ? c.files.erase(it) : std::next(it);
    }
    return c.folders.erase(path) > 0;
  }
  bool openFileForRead(const char*, const std::string& path, HalFile& file) {
    auto& c = fault_storage::card();
    ++c.opens;
    const auto found = c.files.find(path);
    if (c.failOpenRead.count(path) || found == c.files.end()) return false;
    file = HalFile(path, found->second, false);
    return true;
  }
  bool openFileForRead(const char* tag, const char* path, HalFile& file) {
    return openFileForRead(tag, std::string(path), file);
  }
  bool openFileForWrite(const char*, const std::string& path, HalFile& file) {
    auto& c = fault_storage::card();
    ++c.opens;
    c.writeOpens.push_back(path);
    if (c.failOpenWrite.count(path) || !c.step()) return false;
    auto data = std::make_shared<fault_storage::Data>();
    c.files[path] = data;
    file = HalFile(path, std::move(data), true);
    return true;
  }
  bool openFileForWrite(const char* tag, const char* path, HalFile& file) {
    return openFileForWrite(tag, std::string(path), file);
  }

  bool readFileToString(const char* tag, const std::string& path, const size_t cap, std::string& out) {
    HalFile file;
    if (!openFileForRead(tag, path, file)) return false;
    if (file.size() > cap) {
      file.close();
      return false;
    }
    out.assign(file.size(), '\0');
    const bool read = out.empty() || file.read(&out[0], out.size()) == static_cast<int>(out.size());
    file.close();
    if (!read) out.clear();
    return read;
  }

  // SdFat-style open: O_CREAT makes a missing file, O_TRUNC empties it, otherwise the bytes
  // stay and a write overwrites them in place. An empty HalFile when refused.
  HalFile open(const char* path, const int flags = O_RDONLY) {
    auto& c = fault_storage::card();
    ++c.opens;
    const bool writable = (flags & (O_WRONLY | O_RDWR)) != 0;
    if (writable) c.writeOpens.push_back(path);
    if ((writable ? c.failOpenWrite : c.failOpenRead).count(path)) return {};
    auto found = c.files.find(path);
    if (found == c.files.end()) {
      if (!(flags & O_CREAT) || !c.step()) return {};
      found = c.files.emplace(path, std::make_shared<fault_storage::Data>()).first;
    } else if (flags & O_TRUNC) {
      if (!c.step()) return {};
      found->second->bytes.clear();
    }
    return HalFile(path, found->second, writable);
  }

  // Names of the files directly in a folder, in name order.
  std::vector<std::string> listFiles(const char* directory, const size_t limit = SIZE_MAX) const {
    std::vector<std::string> names;
    const std::string prefix = std::string(directory) + "/";
    for (const auto& entry : fault_storage::card().files) {
      const std::string& path = entry.first;
      if (names.size() < limit && path.compare(0, prefix.size(), prefix) == 0 &&
          path.find('/', prefix.size()) == std::string::npos) {
        names.push_back(path.substr(prefix.size()));
      }
    }
    return names;
  }

  // Test helpers.
  void put(const std::string& path, std::vector<uint8_t> bytes) {
    fault_storage::card().files[path] = std::make_shared<fault_storage::Data>(fault_storage::Data{std::move(bytes)});
  }
  const std::vector<uint8_t>* bytes(const std::string& path) const {
    const auto& c = fault_storage::card();
    const auto found = c.files.find(path);
    return found == c.files.end() ? nullptr : &found->second->bytes;
  }
  fault_storage::Card& faults() { return fault_storage::card(); }
};

inline HalStorage Storage;
