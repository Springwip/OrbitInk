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

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <string>

namespace sdfat_safe {

// True when another entry of path's folder starts at the same cluster as `entry` (the
// open file or folder at path): the trace of a rename cut after its new entry.
template <class Volume>
bool sharesFirstCluster(Volume& volume, const char* path, FsFile& entry) {
  const auto first = entry.firstCluster();
  if (first == 0) return false;
  const char* slash = strrchr(path, '/');
  // Path buffer on the stack (with the two FsFile handles, about 400 bytes): callers hold
  // StorageLock on tasks of 4 KB stack or more, and heap churn on every remove is worse.
  // The card's paths stay under 256 bytes (SdFat's own limit is 255).
  char parent[256];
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

// Same result as SdFat remove(path) on a file; a cut only leaks clusters. Like SdFat, which
// opens the file for writing first, a file with the FAT read-only attribute is refused
// (the entry primitives below would erase it: they are also used on the migration's own
// files). Folders are not checked: SdFat rmdir() ignores the attribute too.
template <class Volume>
bool removeFile(Volume& volume, const char* path) {
  FsFile file = volume.open(path, O_RDONLY);
  if (!file || file.isDir() || file.isReadOnly()) {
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

// Same result as removing every file and folder under path, then path itself (an empty
// folder). One sweep finds the first clusters that several entries of a folder share (a cut
// rename); those entries lose only their entry until the last one, which frees the chain.
// Every other file goes entry first, through the handle the listing opened. A folder of n
// entries costs three reads of the folder (removing n paths costs n name lookups, each a
// scan of the folder). If the cluster list cannot be allocated, each file falls back to
// removeFile (slower, same result).
//
// Lock: a guard type constructed around every step (HalStorage::StorageLock on the device,
// as the per-call locking of the HalFile loop this replaces), so other tasks still reach the
// card between two entries of a long removal.
struct NoLock {};
template <class Lock = NoLock, class Volume>
bool removeTree(Volume& volume, const char* path) {
  if (!path || path[0] == '\0' || strcmp(path, "/") == 0) return false;
  FsFile dir;
  {
    Lock lock;
    dir = volume.open(path, O_RDONLY);
  }
  if (!dir || !dir.isDir()) {
    dir.close();
    return false;
  }
  FsFile entry;
  size_t count = 0;
  {
    Lock lock;
    while (entry.openNext(&dir, O_RDONLY)) {
      if (!entry.isDir() && entry.firstCluster() != 0) count++;
      entry.close();
    }
  }
  // Runtime-sized (n x 4 bytes), released on return; nothrow so a full heap only slows the
  // removal down. Plain new: this header also builds in the C++17 host cut tests.
  std::unique_ptr<uint32_t[]> clusters(count ? new (std::nothrow) uint32_t[count] : nullptr);
  size_t shared = 0;  // clusters[0..shared): one copy per extra entry on a shared chain
  if (clusters) {
    Lock lock;
    size_t filled = 0;
    dir.rewind();
    while (filled < count && entry.openNext(&dir, O_RDONLY)) {
      if (!entry.isDir() && entry.firstCluster() != 0) clusters[filled++] = entry.firstCluster();
      entry.close();
    }
    std::sort(clusters.get(), clusters.get() + filled);
    for (size_t i = 1; i < filled; i++) {
      if (clusters[i] == clusters[i - 1]) clusters[shared++] = clusters[i];
    }
  }
  {
    Lock lock;
    dir.rewind();
  }
  std::string child;
  char name[128];  // as the HalFile loop this replaces; a longer name fails the removal
  bool ok = true;
  while (ok) {
    {
      Lock lock;
      if (!entry.openNext(&dir, O_RDONLY)) break;
      if (!entry.isDir() && entry.isReadOnly()) {  // refused as removeFile() does
        entry.close();
        ok = false;
        break;
      }
      if (!entry.isDir() && (clusters || !count)) {
        // Removed through the handle the listing opened: no lookup by name (a name lookup
        // scans the folder, so n removals by path cost n^2 folder reads).
        const uint32_t first = entry.firstCluster();
        uint32_t* const end = clusters.get() + shared;
        uint32_t* const hit = first && shared ? std::find(clusters.get(), end, first) : end;
        if (hit != end) {
          // Another entry here still uses this chain: erase this entry only.
          *hit = *(end - 1);
          shared--;
          ok = entry.removeEntryOnly();
        } else {
          ok = entry.removeEntryFirst();
        }
        continue;
      }
      const bool isDir = entry.isDir();
      const size_t length = entry.getName(name, sizeof(name));
      entry.close();
      if (length == 0) {  // SdFat yields "" for a name longer than the buffer
        ok = false;
        break;
      }
      child.assign(path);
      if (child.back() != '/') child += '/';
      child += name;
      if (!isDir) {
        ok = removeFile(volume, child.c_str());  // no cluster list: the slow, same-result way
        continue;
      }
    }
    ok = removeTree<Lock>(volume, child.c_str());  // takes the lock itself
  }
  Lock lock;
  dir.close();
  return ok && removeEmptyDir(volume, path);
}

// Moves `at` past the next name of a path. False when there is none left.
inline bool skipPathName(const char*& at) {
  while (*at == '/') at++;
  if (!*at) return false;
  while (*at && *at != '/') at++;
  return true;
}

// The end, in `to`, of the folder met at the depth of `from`; null when `to` is not deeper.
inline const char* ancestorEndAtDepthOf(const char* from, const char* to) {
  size_t names = 0;
  while (skipPathName(from)) {
    names++;
    if (!skipPathName(to)) return nullptr;
  }
  const char* const end = to;
  return names > 0 && skipPathName(to) ? end : nullptr;
}

// Same result as SdFat rename(), except that a folder is never moved into itself or one of its
// subfolders. SdFat accepts it and answers success: the folder then hangs below itself, out of
// reach from the root with all it holds. The folder met at the same depth on the new path is
// compared by first cluster, so case and short names (FAT ignores the first) cannot hide it.
template <class Volume>
bool rename(Volume& volume, const char* from, const char* to) {
  if (!from || !to) return false;
  const char* const ancestorEnd = ancestorEndAtDepthOf(from, to);
  if (ancestorEnd) {
    FsFile moved = volume.open(from, O_RDONLY);
    const auto first = moved && moved.isDir() ? moved.firstCluster() : 0;
    moved.close();
    if (first != 0) {
      char path[256];  // as in sharesFirstCluster()
      const size_t length = static_cast<size_t>(ancestorEnd - to);
      if (length >= sizeof(path)) return false;
      memcpy(path, to, length);
      path[length] = '\0';
      FsFile ancestor = volume.open(path, O_RDONLY);
      const bool inside = ancestor && ancestor.isDir() && ancestor.firstCluster() == first;
      ancestor.close();
      if (inside) return false;
    }
  }
  return volume.rename(from, to);
}

}  // namespace sdfat_safe
