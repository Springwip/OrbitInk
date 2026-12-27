#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
using String = std::string;
inline unsigned long millis() {
  static unsigned long value = 0;
  return value++;
}
inline void delay(unsigned) {}
inline unsigned heapFree = 100000, heapLargest = 100000;
struct EspFake {
  unsigned getFreeHeap() { return heapFree; }
  unsigned getMaxAllocHeap() { return heapLargest; }
};
inline EspFake ESP;
inline constexpr int WL_CONNECTED = 3;
struct WifiFake {
  int status() { return 3; }
  int RSSI() { return -50; }
};
inline WifiFake WiFi;
struct Stream {
  virtual size_t write(const uint8_t*, size_t) = 0;
};
namespace base64 {
inline String encode(const char*) { return "credentials"; }
}  // namespace base64
namespace AppVersion {
inline const char* userAgent() { return "test"; }
}  // namespace AppVersion
#define LOG_ERR(...) ((void)0)
#define LOG_INF(...) ((void)0)
#define LOG_DBG(...) ((void)0)
template <class T>
auto makeUniqueNoThrow(size_t n) {
  return std::unique_ptr<T>(new std::remove_extent_t<T>[n]);
}
template <class T>
auto makeUniqueNoThrow() {
  return std::unique_ptr<T>(new T());
}
using HeapByteBuffer = std::unique_ptr<uint8_t[]>;
inline bool psramAvailable = true;
inline HeapByteBuffer makePsramByteBufferNoThrow(size_t n) {
  return psramAvailable ? HeapByteBuffer(new uint8_t[n]) : HeapByteBuffer();
}
inline constexpr int O_WRONLY = 1, O_APPEND = 2;
inline std::map<std::string, std::string> files;
inline bool failWrite = false, failSync = false, failClose = false, failDirectoryIteration = false;
inline bool failFilesystemSync = false;
inline size_t filesystemSyncCalls = 0;
inline uint64_t cardCapacity = 0, cardUsedBytes = 0;
inline size_t fileWriteOpens = 0, capacityChecks = 0;
// CardSpace::isQuickToCount() (CardSpaceStub.cpp): true for exFAT, false for FAT32.
inline bool cardQuickToCount = true;
inline size_t usedSpaceCounts = 0;
inline std::map<std::string, size_t> fileSyncCallsByPath;
inline std::map<std::string, std::vector<size_t>> fileWriteSizesByPath;
inline size_t failWriteAt = 0;  // the Nth write of a file fails (1 = first); 0 = none
inline std::set<std::string> failRemovePaths, failRenameSources, failDirectoryIterationPaths, failClosePaths,
    failGetNamePaths;
struct FsFile {
  std::string path;
  bool opened = false;
  bool directory = false;
  bool iterationFailedState = false;
  bool allocationFailedState = false;
  size_t nextChild = 0;
  operator bool() const { return opened; }
  size_t fileSize() const { return files[path].size(); }
  uint64_t fileSize64() const { return files[path].size(); }
  size_t position() const { return files[path].size(); }
  size_t write(const uint8_t* data, size_t n) {
    fileWriteSizesByPath[path].push_back(n);
    if (failWrite || fileWriteSizesByPath[path].size() == failWriteAt) return 0;
    files[path].append((const char*)data, n);
    return n;
  }
  size_t getName(char* name, size_t capacity) {
    if (failGetNamePaths.count(path)) return 0;
    const auto slash = path.find_last_of('/');
    const auto base = slash == std::string::npos ? path : path.substr(slash + 1);
    if (base.size() >= capacity) return 0;
    std::memcpy(name, base.c_str(), base.size() + 1);
    return base.size();
  }
  FsFile openNextFile();
  bool isDirectory() const { return directory; }
  bool iterationFailed() const { return iterationFailedState; }
  bool allocationFailed() const { return allocationFailedState; }
  bool sync() {
    ++fileSyncCallsByPath[path];
    return !failSync;
  }
  bool close() {
    opened = false;
    return !failClose && !failClosePaths.count(path);
  }
};
using HalFile = FsFile;
struct StorageFake {
  bool ensureDirectoryExists(const char*) { return true; }
  bool syncFilesystem() {
    ++filesystemSyncCalls;
    return !failFilesystemSync;
  }
  FsFile open(const char* p);
  bool readFileToString(const char*, const std::string& p, size_t cap, std::string& out) {
    if (!exists(p.c_str()) || files[p].size() > cap) return false;
    out = files[p];
    return true;
  }
  uint64_t totalBytes() {
    ++capacityChecks;
    return cardCapacity;
  }
  uint64_t usedBytes() {
    ++usedSpaceCounts;
    return cardUsedBytes;
  }
  bool exists(const char* p) { return files.count(p); }
  bool remove(const char* p) { return !failRemovePaths.count(p) && files.erase(p) > 0; }
  bool rename(const char* a, const char* b) {
    if (failRenameSources.count(a) || !exists(a) || exists(b)) return false;
    files[b] = std::move(files[a]);
    files.erase(a);
    return true;
  }
  bool openFileForRead(const char*, const char* p, FsFile& f) {
    f = {p, exists(p)};
    return bool(f);
  }
  bool openFileForWrite(const char*, const char* p, FsFile& f) {
    ++fileWriteOpens;
    files[p].clear();
    f = {p, true};
    return true;
  }
  FsFile open(const char* p, int) {
    ++fileWriteOpens;
    return {p, true};
  }
};
inline StorageFake Storage;
inline FsFile StorageFake::open(const char* path) {
  const std::string prefix = std::string(path) == "/" ? "/" : std::string(path) + "/";
  bool hasChildren = false;
  for (const auto& [candidate, value] : files) {
    (void)value;
    if (candidate.compare(0, prefix.size(), prefix) == 0 && candidate.size() > prefix.size()) {
      hasChildren = true;
      break;
    }
  }
  const bool isDirectory = std::string(path) == "/" || hasChildren;
  return {path, files.count(path) != 0 || isDirectory, isDirectory};
}
inline FsFile FsFile::openNextFile() {
  if (!opened || !directory) return {};
  if (failDirectoryIteration || failDirectoryIterationPaths.count(path)) {
    iterationFailedState = true;
    return {};
  }
  const std::string prefix = path == "/" ? "/" : path + "/";
  std::set<std::string> children;
  for (const auto& [candidate, value] : files) {
    (void)value;
    if (candidate.compare(0, prefix.size(), prefix) != 0 || candidate.size() <= prefix.size()) continue;
    const auto slash = candidate.find('/', prefix.size());
    children.insert(candidate.substr(0, slash == std::string::npos ? candidate.size() : slash));
  }
  if (nextChild >= children.size()) return {};
  auto child = children.begin();
  std::advance(child, nextChild++);
  return Storage.open(child->c_str());
}
struct Reply {
  int status = 200;
  std::string body;
  size_t length = 0;
  std::string range;
  bool complete = true;
  std::string location;
  std::string etag = "\"v1\"";
  std::string disposition;
  std::vector<std::string> extraDispositions;
  size_t chunkSize = 0;
  bool transportFailureAfterHeaders = false;
  std::string authenticate;
  std::vector<std::string> extraAuthenticate;
  std::string transferEncoding;
  bool connectionRefused = false;
};
inline std::vector<Reply> replies;
inline size_t nextReply = 0;
inline std::vector<std::map<std::string, std::string>> requests;
inline std::vector<std::string> requestUrls;
using esp_err_t = int;
inline constexpr int ESP_OK = 0;
inline size_t secureLive = 0, secureNextId = 0;
inline std::vector<size_t> secureIds;
inline std::vector<bool> reuseRequests;
inline size_t secureGets = 0;
namespace freeink {
class SecureHttpClient {
  size_t id = ++secureNextId;
  bool reuse = false;
  Reply reply;
  bool stopped = false, wasAborted = false;
  size_t index = 0;

 public:
  SecureHttpClient() { ++secureLive; }
  ~SecureHttpClient() { --secureLive; }
  void setReuse(bool on) { reuse = on; }
  void setTimeout(int) {}
  void setInsecure() {}
  void setUserAgent(const char*) {}
  bool begin(const std::string& url) {
    if (nextReply >= replies.size()) return false;
    reply = replies[nextReply++];
    stopped = wasAborted = false;
    secureIds.push_back(id);
    reuseRequests.push_back(reuse);
    index = requests.size();
    requests.emplace_back();
    requestUrls.push_back(url);
    return true;
  }
  void addHeader(const std::string& k, const std::string& v) { requests[index][k] = v; }
  bool connect(const std::function<bool()>& abort) {
    if (abort && abort()) {
      wasAborted = true;
      return false;
    }
    return !reply.connectionRefused;
  }
  int GET(const std::function<bool(const uint8_t*, size_t)>& write, const std::function<bool()>& abort) {
    ++secureGets;
    if (abort && abort()) {
      wasAborted = true;
      return reply.status;
    }
    size_t position = 0;
    while (position < reply.body.size()) {
      const size_t count =
          std::min(reply.chunkSize ? reply.chunkSize : reply.body.size(), reply.body.size() - position);
      stopped = !write((const uint8_t*)reply.body.data() + position, count);
      if (stopped) break;
      position += count;
    }
    return reply.transportFailureAfterHeaders ? -1 : reply.status;
  }
  int getStatus() const { return reply.status; }
  bool hasContentLength() const { return reply.length > 0; }
  size_t getContentLength() const { return reply.length; }
  std::string getHeader(const char* key) const {
    return std::string(key) == "transfer-encoding"     ? reply.transferEncoding
           : std::string(key) == "www-authenticate"    ? reply.authenticate
           : std::string(key) == "content-range"       ? reply.range
           : std::string(key) == "etag"                ? reply.etag
           : std::string(key) == "location"            ? reply.location
           : std::string(key) == "content-disposition" ? reply.disposition
                                                       : std::string{};
  }
  std::vector<std::pair<std::string, std::string>> getHeaders() const {
    std::vector<std::pair<std::string, std::string>> out;
    out.emplace_back("www-authenticate", reply.authenticate);
    for (const auto& h : reply.extraAuthenticate) out.emplace_back("www-authenticate", h);
    return out;
  }
  const std::string* getUniqueHeader(const char* key) const {
    if (!std::strcmp(key, "www-authenticate") && reply.extraAuthenticate.empty() && !reply.authenticate.empty())
      return &reply.authenticate;
    if (std::strcmp(key, "content-disposition") != 0 || !reply.extraDispositions.empty() || reply.disposition.empty())
      return nullptr;
    return &reply.disposition;
  }
  bool aborted() const { return wasAborted; }
  bool callbackAborted() const { return stopped; }
  bool responseComplete() const { return reply.complete; }
};
}  // namespace freeink
