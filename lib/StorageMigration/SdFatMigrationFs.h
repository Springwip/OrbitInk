#pragma once

// The migration's file operations on SdFat (FAT32 and exFAT), shared by the firmware
// (HalStorage, over SDCardManager) and the real-SdFat cut test (over a bare FsVolume), so
// the cut test exercises the adapter the device runs. Needs SdFat with the OrbitInk
// patches 0004-0008 (removeEntryOnly, removeEntryFirst).
//
// Volume: anything with FsFile open(path, oflag), exists(path), mkdir(path, pFlag) and
// rename(from, to): FsVolume, SDCardManager.

#include <FsLib/FsLib.h>

#include <cstring>

#include "StorageMigration.h"

namespace storage_migration {

template <class Volume>
class SdFatMigrationFs : public Fs {
 public:
  explicit SdFatMigrationFs(Volume& volume) : volume_(volume) {}

  bool exists(const char* path) override { return volume_.exists(path); }
  bool isDirectory(const char* path) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file) return false;
    const bool dir = file.isDir();
    file.close();
    return dir;
  }
  bool isEmptyDirectory(const char* path) override {
    FsFile dir = volume_.open(path, O_RDONLY);
    if (!dir || !dir.isDir()) return false;
    FsFile entry;
    const bool empty = !entry.openNext(&dir, O_RDONLY);
    entry.close();
    dir.close();
    return empty;
  }
  bool isSoundDirectory(const char* path) override {
    FsFile dir = volume_.open(path, O_RDONLY);
    if (!dir || !dir.isDir()) return false;
    // A folder always owns a cluster; a cut mkdir can leave the entry without one.
    if (dir.firstCluster() == 0) {
      dir.close();
      return false;
    }
    // exFAT folders have a data length (one cluster at least) and no "." and "..";
    // FAT folders have a size of 0 and start with "." and "..".
    if (dir.fileSize() > 0) {
      dir.close();
      return true;
    }
    uint8_t entries[64];
    const bool sound = dir.read(entries, sizeof(entries)) == static_cast<int>(sizeof(entries)) &&
                       memcmp(entries, ".          ", 11) == 0 && (entries[11] & 0x10) &&
                       memcmp(entries + 32, "..         ", 11) == 0 && (entries[43] & 0x10);
    dir.close();
    return sound;
  }
  uint32_t firstCluster(const char* path) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file) return 0;
    const uint32_t cluster = file.firstCluster();
    file.close();
    return cluster;
  }
  uint64_t fileSize(const char* path) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file) return 0;
    const uint64_t size = file.isDir() ? 0 : file.fileSize();
    file.close();
    return size;
  }
  bool rename(const char* from, const char* to) override { return volume_.rename(from, to); }
  bool removeEmptyDirectory(const char* path) override {
    FsFile dir = volume_.open(path, O_RDONLY);
    if (!dir || !dir.isDir()) return false;
    FsFile entry;
    if (isSoundDirectory(path) && entry.openNext(&dir, O_RDONLY)) return false;  // not empty
    return dir.removeEntryFirst();
  }
  bool removeFile(const char* path) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file || file.isDir()) return false;
    return file.removeEntryFirst();
  }
  bool removeEntryOnly(const char* path) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file) return false;
    return file.removeEntryOnly();
  }
  bool mkdir(const char* path) override { return volume_.mkdir(path, false); }
  int readFile(const char* path, char* buffer, size_t capacity) override {
    FsFile file = volume_.open(path, O_RDONLY);
    if (!file || file.isDir()) return -1;
    const int length = file.read(buffer, capacity);
    file.close();
    return length;
  }
  bool writeFileInPlace(const char* path, const char* data, size_t length) override {
    FsFile file = volume_.open(path, O_RDWR | O_CREAT);
    if (!file) return false;
    const uint64_t size = file.fileSize();
    const bool ok =
        (size == 0 || size == length) && file.seekSet(0) && file.write(data, length) == length && file.sync();
    return file.close() && ok;
  }

 private:
  Volume& volume_;
};

}  // namespace storage_migration
