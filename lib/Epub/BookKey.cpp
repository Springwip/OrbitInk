#include "BookKey.h"

#include <FilePublication.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstring>
#include <mutex>

namespace bookkey {

namespace {
std::mutex keyLock;
// v2: magic(4) version(1) keyLen(1) expiresAt(8, LE) | iv(12) | wrapped key
// (keyLen) | tag(16). The 14-byte header is the GCM additional data.
// v1 (read-only compat): 13-byte header without keyLen; key is 16 bytes.
constexpr uint8_t MAGIC[4] = {'F', 'I', 'B', 'K'};
constexpr uint8_t VERSION = 2;
constexpr size_t HEADER_LEN = 14;
constexpr size_t V1_HEADER_LEN = 13;
constexpr size_t IV_LEN = 12;
constexpr size_t TAG_LEN = 16;
constexpr size_t KEY_LEN = 16;
constexpr size_t MAX_KEY_LEN = 32;
constexpr size_t MAX_FILE_LEN = HEADER_LEN + IV_LEN + MAX_KEY_LEN + TAG_LEN;

std::string keyPath(const std::string& bookPath) { return bookPath + ".key"; }

// Older firmware briefly used the adjacent .old name during key replacement.
// Check its record shape before treating a possibly user-owned sibling as a key.
bool isWrappedKeyFile(const std::string& path) {
  FsFile file;
  if (!Storage.openFileForRead("BKEY", path, file)) return false;
  uint8_t header[HEADER_LEN] = {};
  const size_t size = file.size();
  bool valid = false;
  if (size >= V1_HEADER_LEN && size <= MAX_FILE_LEN) {
    const size_t headerSize = size >= HEADER_LEN ? HEADER_LEN : V1_HEADER_LEN;
    if (file.read(header, headerSize) == static_cast<int>(headerSize) && memcmp(header, MAGIC, sizeof(MAGIC)) == 0) {
      if (header[4] == 1) {
        valid = size == V1_HEADER_LEN + IV_LEN + KEY_LEN + TAG_LEN;
      } else if (header[4] == VERSION && (header[5] == KEY_LEN || header[5] == MAX_KEY_LEN)) {
        valid = size == HEADER_LEN + IV_LEN + header[5] + TAG_LEN;
      }
    }
  }
  return file.close() && valid;
}

}  // namespace

bool hasSidecar(const std::string& bookPath) {
  if (!FsHelpers::hasEpubExtension(bookPath)) return false;
  const std::string path = keyPath(bookPath);
  return Storage.exists(path.c_str()) || (Storage.exists(bookPath.c_str()) && isWrappedKeyFile(path + ".old"));
}

bool moveFile(const std::string& from, const std::string& to) {
  std::lock_guard<std::mutex> guard(keyLock);
  if (!FilePublication::recover()) return false;
  if (Storage.exists(to.c_str())) return false;
  const bool keyed = hasSidecar(from);
  if (!keyed) return !hasSidecar(to) && Storage.rename(from.c_str(), to.c_str());
  if (!FsHelpers::hasEpubExtension(to)) return false;

  const std::string src = keyPath(from), dst = keyPath(to);
  // Copy the wrapped bytes before publishing the book. At every reset point
  // the existing book still has its key. An identical staged key permits retry.
  FsFile file;
  uint8_t wrapped[MAX_FILE_LEN];
  const auto readPath = Storage.exists(src.c_str()) ? src : src + ".old";
  if (readPath != src && !isWrappedKeyFile(readPath)) return false;
  if (!Storage.openFileForRead("BKEY", readPath, file)) return false;
  const size_t size = file.size();
  const bool loaded = size && size <= sizeof(wrapped) && file.read(wrapped, size) == static_cast<int>(size);
  if (!file.close() || !loaded) return false;
  if (Storage.exists(dst.c_str())) {
    uint8_t other[MAX_FILE_LEN];
    if (!Storage.openFileForRead("BKEY", dst, file)) return false;
    const bool same = file.size() == size && file.read(other, size) == static_cast<int>(size) &&
                      std::memcmp(wrapped, other, size) == 0;
    if (!file.close() || !same) return false;
  } else {
    std::string tmp;
    if (!FilePublication::stagePath(dst, "book-key", tmp)) return false;
    if (!Storage.openFileForWrite("BKEY", tmp, file)) return false;
    const bool written = file.write(wrapped, size) == size && file.sync();
    if (!file.close() || !written || !Storage.rename(tmp.c_str(), dst.c_str())) {
      Storage.remove(tmp.c_str());
      return false;
    }
  }
  if (!Storage.rename(from.c_str(), to.c_str())) {
    if (!Storage.remove(dst.c_str())) LOG_ERR("BKEY", "Could not clean staged key: %s", dst.c_str());
    return false;
  }
  if (!Storage.remove(src.c_str())) LOG_ERR("BKEY", "Could not clean old key: %s", src.c_str());
  return true;
}

}  // namespace bookkey
