#pragma once

// Removing a file or an empty folder on SdFat (FAT32 and exFAT) so that a power cut can
// never leave two files sharing data (beta.3 n° 19, SDF-2). Shared by the firmware
// (HalStorage::remove and rmdir, over SDCardManager) and the real-SdFat cut test (over a
// bare FsVolume), so the test exercises the code the device runs. Needs SdFat with the
// OrbitInk patches 0004-0008 (removeEntryOnly, removeEntryFirst).
//
// Two SdFat orders made the firmware's safe writes (write a temporary file, then remove
// and rename) unsafe on a cut:
//   - remove() frees the clusters, then marks the entry deleted. A cut in between leaves an
//     entry pointing at free clusters, which the next file written takes: two files share
//     the same data. removeEntryFirst() marks the entry first: a cut only leaks clusters.
//   - rename() writes the new entry, then marks the old one deleted (without freeing). A
//     cut in between leaves two entries sharing one chain, typically "x.tmp" and "x". The
//     recovery that removes the leftover "x.tmp" would free the clusters "x" still uses.
//     When another entry of the same folder starts at the same cluster, only the entry is
//     erased (removeEntryOnly()). A rename across folders cut at that point is not seen
//     here (the folder is the only one scanned): the firmware renames across folders only
//     to move books and caches, not in its safe writes.
//
// Volume: anything with FsFile open(path, oflag): FsVolume, SDCardManager.

#include <FsLib/FsLib.h>

#include <cstring>

namespace sdfat_safe {

// True when another entry of path's folder starts at the same cluster as `entry` (the
// open file or folder at path): the trace of a rename cut after its new entry.
template <class Volume>
bool sharesFirstCluster(Volume& volume, const char* path, FsFile& entry) {
  const auto first = entry.firstCluster();
  if (first == 0) return false;
  const char* slash = strrchr(path, '/');
  char parent[256];  // the card's paths stay well under 256 bytes (SdFat's own limit is 255)
  if (!slash || slash == path) {
    strcpy(parent, "/");
  } else {
    const size_t length = static_cast<size_t>(slash - path);
    if (length >= sizeof(parent)) return false;
    memcpy(parent, path, length);
    parent[length] = '\0';
  }
  FsFile dir = volume.open(parent, O_RDONLY);
  if (!dir || !dir.isDir()) {
    dir.close();
    return false;
  }
  const uint32_t own = entry.dirIndex();
  bool shared = false;
  FsFile other;
  while (!shared && other.openNext(&dir, O_RDONLY)) {
    shared = other.dirIndex() != own && other.firstCluster() == first;
    other.close();
  }
  dir.close();
  return shared;
}

// Same result as SdFat remove(path) on a file; a cut only leaks clusters.
template <class Volume>
bool removeFile(Volume& volume, const char* path) {
  FsFile file = volume.open(path, O_RDONLY);
  if (!file || file.isDir()) {
    file.close();
    return false;
  }
  if (sharesFirstCluster(volume, path, file)) return file.removeEntryOnly();
  return file.removeEntryFirst();
}

// Same result as SdFat rmdir(path) (an empty folder only); a cut only leaks clusters.
template <class Volume>
bool removeEmptyDir(Volume& volume, const char* path) {
  if (!path || strcmp(path, "/") == 0) return false;
  FsFile dir = volume.open(path, O_RDONLY);
  if (!dir || !dir.isDir()) return false;
  FsFile entry;
  if (entry.openNext(&dir, O_RDONLY)) {  // not empty (as rmdir: dot entries and deleted ones aside)
    entry.close();
    dir.close();
    return false;
  }
  if (sharesFirstCluster(volume, path, dir)) return dir.removeEntryOnly();
  return dir.removeEntryFirst();
}

}  // namespace sdfat_safe
