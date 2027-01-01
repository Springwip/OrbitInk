#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
class ZipFile {
 public:
  struct EntryTarget {
    uint64_t hash;
    uint16_t len;
    uint16_t index;
    const char* path;
  };
  struct EntryIdentity {
    uint32_t crc32 = 0;
    bool found = false;
  };
  explicit ZipFile(const std::string&) {}
  static uint64_t fnvHash64(const char*, const size_t size) { return size; }
  void fillEntryIdentities(const EntryTarget*, const size_t count, EntryIdentity* out, size_t) {
    for (size_t i = 0; i < count; ++i) out[i].found = true;
  }
};
