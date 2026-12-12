#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dictionary_test {
inline std::map<std::string, std::string> files;
inline std::map<std::string, int> readers;
inline std::map<std::string, size_t> bytesRead;
inline bool failRead = false;
inline bool failWrite = false;
inline bool failSync = false;
inline unsigned duplicateOpens = 0;
}  // namespace dictionary_test
class HalFile {
 public:
  std::string path;
  size_t pos = 0;
  bool opened = false;
  // A directory handle (Storage.open on a folder): its direct children's names.
  bool directory = false;
  std::vector<std::pair<std::string, bool>> children;  // name, is a folder
  size_t nextChild = 0;
  HalFile() = default;
  HalFile(const HalFile&) = delete;
  HalFile(HalFile&& other) noexcept { *this = std::move(other); }
  HalFile& operator=(HalFile&& other) noexcept {
    close();
    path = std::move(other.path);
    pos = other.pos;
    opened = std::exchange(other.opened, false);
    directory = other.directory;
    children = std::move(other.children);
    nextChild = other.nextChild;
    return *this;
  }
  ~HalFile() { close(); }
  explicit operator bool() const { return opened || directory || !path.empty(); }
  bool isDirectory() const { return directory; }
  void rewindDirectory() { nextChild = 0; }
  void getName(char* out, size_t size) const {
    const size_t slash = path.rfind('/');
    std::snprintf(out, size, "%s", path.c_str() + (slash == std::string::npos ? 0 : slash + 1));
  }
  HalFile openNextFile();
  bool close() {
    if (opened) --dictionary_test::readers[path];
    opened = false;
    return true;
  }
  bool sync() { return !dictionary_test::failSync; }
  bool isOpen() const { return opened; }
  size_t fileSize() const { return opened ? dictionary_test::files.at(path).size() : 0; }
  size_t position() const { return pos; }
  bool available() const { return pos < fileSize(); }
  bool seekSet(size_t offset) {
    if (!opened || offset > fileSize()) return false;
    pos = offset;
    return true;
  }
  int read(void* out, size_t count) {
    if (!opened || dictionary_test::failRead) return -1;
    count = std::min(count, fileSize() - pos);
    dictionary_test::bytesRead[path] += count;
    std::memcpy(out, dictionary_test::files.at(path).data() + pos, count);
    pos += count;
    return static_cast<int>(count);
  }
  int read() {
    uint8_t c;
    return read(&c, 1) == 1 ? c : -1;
  }
  int write(const void* data, size_t count) {
    if (!opened || dictionary_test::failWrite) return -1;
    auto& bytes = dictionary_test::files[path];
    if (pos + count > bytes.size()) bytes.resize(pos + count);
    std::memcpy(bytes.data() + pos, data, count);
    pos += count;
    return static_cast<int>(count);
  }
};
struct TestStorage {
  HalFile open(const char* path);
  bool ensureDirectoryExists(const char*) { return true; }
  bool exists(const char* path) { return dictionary_test::files.count(path); }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    file.close();
    if (!exists(path)) return false;
    if (dictionary_test::readers[path]) {
      ++dictionary_test::duplicateOpens;
      return false;
    }
    file.path = path;
    file.pos = 0;
    file.opened = true;
    ++dictionary_test::readers[path];
    return true;
  }
  bool openFileForWrite(const char* tag, const char* path, HalFile& file) {
    dictionary_test::files[path].clear();
    return openFileForRead(tag, path, file);
  }
  bool openFileForWrite(const char* tag, const std::string& path, HalFile& file) {
    return openFileForWrite(tag, path.c_str(), file);
  }
  bool remove(const char* path) { return dictionary_test::files.erase(path); }
  bool rename(const char* from, const char* to) {
    if (!exists(from)) return false;
    dictionary_test::files[to] = std::move(dictionary_test::files[from]);
    return remove(from);
  }
};
inline TestStorage Storage;

// Folders exist implicitly as the prefixes of the files' paths.
inline HalFile TestStorage::open(const char* path) {
  HalFile dir;
  std::string prefix = std::string(path) + "/";
  for (const auto& entry : dictionary_test::files) {
    if (entry.first.compare(0, prefix.size(), prefix) != 0) continue;
    const std::string rest = entry.first.substr(prefix.size());
    const size_t slash = rest.find('/');
    const std::string child = rest.substr(0, slash);
    const bool folder = slash != std::string::npos;
    if (std::none_of(dir.children.begin(), dir.children.end(), [&](const auto& c) { return c.first == child; }))
      dir.children.emplace_back(child, folder);
  }
  if (!dir.children.empty()) {
    dir.directory = true;
    dir.path = path;
  }
  return dir;
}

inline HalFile HalFile::openNextFile() {
  HalFile next;
  if (!directory || nextChild >= children.size()) return next;
  const auto& child = children[nextChild++];
  next.path = path + "/" + child.first;
  next.directory = child.second;
  return next;
}
