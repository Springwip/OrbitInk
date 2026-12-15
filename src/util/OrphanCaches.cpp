#include "OrphanCaches.h"

#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>

#include <cstring>
#include <string>

#include "BookCacheUtils.h"
#include "sync/ProgressBookIterator.h"

namespace {
constexpr char CACHE_ROOT[] = ORBITINK_DATA_DIR;

// Bytes of the files a cache clear removes, subfolders (chapter layouts) included.
uint64_t derivedBytes(const std::string& dir, const bool topLevel) {
  uint64_t total = 0;
  auto folder = Storage.open(dir.c_str());
  if (!folder || !folder.isDirectory()) {
    if (folder) folder.close();
    return 0;
  }
  char name[128];
  for (auto entry = folder.openNextFile(); entry; entry = folder.openNextFile()) {
    entry.getName(name, sizeof(name));
    if (entry.isDirectory()) {
      const std::string sub = dir + "/" + name;
      entry.close();
      total += derivedBytes(sub, false);
      continue;
    }
    if (!topLevel || !isBookUserStateFileName(name)) total += entry.size();
    entry.close();
  }
  folder.close();
  return total;
}

bool walk(OrphanCaches::Summary& out, const bool clean) {
  out = {};
  auto root = Storage.open(CACHE_ROOT);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    LOG_ERR("ORPHAN", "Cannot open the cache folder");
    return false;
  }
  char name[128];
  std::string cachePath;
  std::string bookPath;
  // Directory handles stay open across the walk: the clears below only touch the
  // entries of one cache folder, never the root's own entries.
  for (auto entry = root.openNextFile(); entry; entry = root.openNextFile()) {
    entry.getName(name, sizeof(name));
    const bool candidate = entry.isDirectory() && strncmp(name, "epub_", 5) == 0;
    entry.close();
    if (!candidate) continue;
    cachePath = std::string(CACHE_ROOT) + "/" + name;
    if (!ProgressBookIterator::recordedPath(cachePath, bookPath)) continue;  // no record: not ours to judge
    if (Storage.exists(bookPath.c_str())) continue;
    const uint64_t bytes = derivedBytes(cachePath, true);
    if (bytes == 0) continue;  // already cleaned: only the reading state is left
    if (clean && !clearBookCachePreservingUserState(bookPath)) {
      LOG_ERR("ORPHAN", "Cannot clean %s", cachePath.c_str());
      out.failed++;
      continue;
    }
    out.books++;
    out.bytes += bytes;
  }
  root.close();
  LOG_INF("ORPHAN", "%s %u caches, %llu bytes, %u failed", clean ? "Cleaned" : "Found", out.books,
          static_cast<unsigned long long>(out.bytes), out.failed);
  return true;
}
}  // namespace

bool OrphanCaches::scan(Summary& out) { return walk(out, false); }

bool OrphanCaches::clean(Summary& out) { return walk(out, true); }
