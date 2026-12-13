#include "FileBatchOps.h"

#include <HalStorage.h>
#include <LibraryDepth.h>
#include <Logging.h>
#include <strings.h>

#include <cstring>

#include "network/ProtectedPaths.h"

namespace filebatch {
namespace {

std::string join(const std::string& folder, const std::string& name) {
  if (name.empty()) return folder;
  if (folder.empty() || folder == "/") return "/" + name;
  return folder + "/" + name;
}

std::string baseName(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }

std::string parentOf(const std::string& path) {
  const auto slash = path.find_last_of('/');
  return slash == 0 || slash == std::string::npos ? "/" : path.substr(0, slash);
}

// Folder levels below the card root ("/" = 0, "/a/b" = 2).
int folderDepth(const std::string& folder) {
  int depth = 0;
  bool inSegment = false;
  for (const char c : folder) {
    if (c == '/') {
      inSegment = false;
    } else if (!inSegment) {
      inSegment = true;
      depth++;
    }
  }
  return depth;
}

int slashes(const std::string& relative) {
  int count = 0;
  for (const char c : relative) count += c == '/';
  return count;
}

bool isSystemName(const char* first, const size_t length) {
  for (const char* system : {"System Volume Information", "XTCache"}) {
    if (strlen(system) == length && strncasecmp(first, system, length) == 0) return true;
  }
  return false;
}

bool isUnder(const std::string& path, const std::string& folder) {
  if (folder == "/") return true;
  return path == folder ||
         (path.size() > folder.size() && path.compare(0, folder.size(), folder) == 0 && path[folder.size()] == '/');
}

bool isDirectory(const std::string& path, bool& directory) {
  HalFile file = Storage.open(path.c_str());
  if (!file) return false;
  directory = file.isDirectory();
  file.close();
  return true;
}

struct TreeEntry {
  std::string relative;
  bool directory;
};

// Lists the whole folder before anything moves: renaming while a directory is being
// enumerated would make the walk skip or revisit entries.
bool listTree(const std::string& root, std::vector<TreeEntry>& out) {
  out.clear();
  std::vector<size_t> folders;  // indices into out; SIZE_MAX stands for the root
  folders.push_back(SIZE_MAX);
  // FAT long names are at most 255 bytes; one buffer serves the whole walk.
  char name[256];
  for (size_t next = 0; next < folders.size(); ++next) {
    const std::string relative = folders[next] == SIZE_MAX ? std::string() : out[folders[next]].relative;
    HalFile dir = Storage.open(join(root, relative).c_str());
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      LOG_ERR("FileBatch", "Cannot list folder: %s", join(root, relative).c_str());
      return false;
    }
    for (HalFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
      name[0] = '\0';
      entry.getName(name, sizeof(name));
      const bool directory = entry.isDirectory();
      entry.close();
      if (name[0] == '\0') continue;
      if (out.size() >= MAX_TREE_ENTRIES) {
        dir.close();
        LOG_ERR("FileBatch", "Folder has more than %u entries, left in place: %s",
                static_cast<unsigned>(MAX_TREE_ENTRIES), root.c_str());
        return false;
      }
      out.push_back({relative.empty() ? std::string(name) : relative + "/" + name, directory});
      if (directory) folders.push_back(out.size() - 1);
    }
    const bool failed = dir.iterationFailed();
    dir.close();
    if (failed) {
      LOG_ERR("FileBatch", "Folder listing failed: %s", join(root, relative).c_str());
      return false;
    }
  }
  return true;
}

// "book.epub.key" (and the older "book.epub.key.old") travel with "book.epub".
bool travelsWithItsBook(const std::vector<TreeEntry>& tree, const std::string& relative) {
  for (const char* suffix : {".key", ".key.old"}) {
    const size_t length = strlen(suffix);
    if (relative.size() <= length || relative.compare(relative.size() - length, length, suffix) != 0) continue;
    const std::string book = relative.substr(0, relative.size() - length);
    for (const auto& entry : tree) {
      if (!entry.directory && entry.relative == book) return true;
    }
  }
  return false;
}

enum class ItemResult : uint8_t { Done, Skipped, Partial, Failed };

ItemResult moveFolder(const std::string& source, const std::string& destinationFolder, MoveFileFn moveFile,
                      void* moveCtx) {
  const std::string target = join(destinationFolder, baseName(source));
  bool targetIsDirectory = false;
  if (isDirectory(target, targetIsDirectory) && !targetIsDirectory) {
    LOG_ERR("FileBatch", "A file already has the folder's name: %s", target.c_str());
    return ItemResult::Skipped;
  }

  std::vector<TreeEntry> tree;
  if (!listTree(source, tree)) return ItemResult::Skipped;

  const int targetDepth = folderDepth(target);
  for (const auto& entry : tree) {
    if (!entry.directory && targetDepth + slashes(entry.relative) > library::LIBRARY_MAX_DEPTH) {
      LOG_ERR("FileBatch", "Would put %s deeper than the Library looks, folder left in place", entry.relative.c_str());
      return ItemResult::Skipped;
    }
  }

  const bool targetExisted = Storage.exists(target.c_str());
  if (!Storage.mkdir(target.c_str())) {
    LOG_ERR("FileBatch", "Cannot create folder: %s", target.c_str());
    return ItemResult::Failed;
  }
  for (const auto& entry : tree) {
    if (!entry.directory) continue;
    const std::string folder = join(target, entry.relative);
    if (!Storage.exists(folder.c_str()) && !Storage.mkdir(folder.c_str())) {
      LOG_ERR("FileBatch", "Cannot create folder: %s", folder.c_str());
      return ItemResult::Failed;
    }
  }

  size_t moved = 0;
  for (const auto& entry : tree) {
    if (entry.directory || travelsWithItsBook(tree, entry.relative)) continue;
    const std::string from = join(source, entry.relative);
    const std::string to = join(target, entry.relative);
    if (Storage.exists(to.c_str())) {
      LOG_INF("FileBatch", "Already at the destination, left in place: %s", from.c_str());
      continue;
    }
    if (moveFile(from, to, moveCtx)) {
      moved++;
    } else {
      LOG_ERR("FileBatch", "Could not move %s", from.c_str());
    }
  }
  // A key whose book did not move stays beside it; one whose book is gone moves alone.
  for (const auto& entry : tree) {
    if (entry.directory || !travelsWithItsBook(tree, entry.relative)) continue;
    const std::string from = join(source, entry.relative);
    if (!Storage.exists(from.c_str())) continue;
    const std::string book = from.substr(0, from.rfind(".key"));
    if (Storage.exists(book.c_str())) continue;
    const std::string to = join(target, entry.relative);
    if (!Storage.exists(to.c_str()) && moveFile(from, to, moveCtx)) moved++;
  }

  // Empty folders go, deepest first; a folder still holding something stays.
  for (auto it = tree.rbegin(); it != tree.rend(); ++it) {
    if (it->directory) Storage.rmdir(join(source, it->relative).c_str());
  }
  Storage.rmdir(source.c_str());
  if (!Storage.exists(source.c_str())) return ItemResult::Done;
  if (moved > 0) return ItemResult::Partial;
  // Nothing moved: do not leave behind the empty folders made for it.
  if (!targetExisted) {
    for (auto it = tree.rbegin(); it != tree.rend(); ++it) {
      if (it->directory) Storage.rmdir(join(target, it->relative).c_str());
    }
    Storage.rmdir(target.c_str());
  }
  return ItemResult::Skipped;
}

ItemResult moveOne(const std::string& source, const std::string& destination, MoveFileFn moveFile, void* moveCtx) {
  if (isUntouchable(source)) return ItemResult::Skipped;
  bool directory = false;
  // Already gone: a key file selected together with its book moved with it.
  if (!isDirectory(source, directory)) return ItemResult::Done;
  if (directory) return moveFolder(source, destination, moveFile, moveCtx);

  if (folderDepth(destination) > library::LIBRARY_MAX_DEPTH) {
    LOG_ERR("FileBatch", "Destination deeper than the Library looks: %s", destination.c_str());
    return ItemResult::Skipped;
  }
  const std::string target = join(destination, baseName(source));
  if (Storage.exists(target.c_str())) {
    LOG_ERR("FileBatch", "Name already taken at the destination: %s", target.c_str());
    return ItemResult::Skipped;
  }
  return moveFile(source, target, moveCtx) ? ItemResult::Done : ItemResult::Failed;
}

void count(Outcome& outcome, const ItemResult result) {
  switch (result) {
    case ItemResult::Done:
      outcome.done++;
      return;
    case ItemResult::Skipped:
      outcome.skipped++;
      return;
    case ItemResult::Partial:
      outcome.partial++;
      return;
    case ItemResult::Failed:
      outcome.failed++;
      return;
  }
}

}  // namespace

bool isUntouchable(const std::string& path) {
  if (path.empty() || path == "/") return true;
  if (protectedpaths::isSensitivePath(path.c_str(), true)) return true;
  size_t start = 0;
  while (start < path.size()) {
    if (path[start] == '/') {
      start++;
      continue;
    }
    size_t end = path.find('/', start);
    if (end == std::string::npos) end = path.size();
    if (path[start] == '.' || isSystemName(path.c_str() + start, end - start)) return true;
    start = end;
  }
  return false;
}

Destination checkDestination(const std::vector<std::string>& paths, const std::string& sourceFolder,
                             const std::string& destination) {
  if (destination != "/" && isUntouchable(destination)) return Destination::Untouchable;
  if (destination == sourceFolder) return Destination::SameFolder;
  for (const auto& path : paths) {
    if (isUnder(destination, path)) return Destination::InsideSelection;
  }
  return Destination::Ok;
}

Outcome moveItems(const std::vector<std::string>& paths, const std::string& destination, MoveFileFn moveFile,
                  void* moveCtx, ProgressFn progress, void* progressCtx) {
  Outcome outcome;
  bool directory = false;
  if (!moveFile || (destination != "/" && isUntouchable(destination)) || !isDirectory(destination, directory) ||
      !directory) {
    LOG_ERR("FileBatch", "Invalid move destination: %s", destination.c_str());
    outcome.skipped = static_cast<uint16_t>(paths.size());
    return outcome;
  }
  for (size_t i = 0; i < paths.size(); ++i) {
    const auto& path = paths[i];
    // Never into itself or into one of its own subfolders, never onto itself.
    const bool loops = isUnder(destination, path) || parentOf(path) == destination;
    count(outcome, loops ? ItemResult::Skipped : moveOne(path, destination, moveFile, moveCtx));
    if (progress) progress(i + 1, paths.size(), progressCtx);
  }
  LOG_INF("FileBatch", "Move to %s: %u done, %u skipped, %u partial, %u failed", destination.c_str(),
          static_cast<unsigned>(outcome.done), static_cast<unsigned>(outcome.skipped),
          static_cast<unsigned>(outcome.partial), static_cast<unsigned>(outcome.failed));
  return outcome;
}

Outcome deleteItems(const std::vector<std::string>& paths, DeleteFn deleteItem, void* deleteCtx, ProgressFn progress,
                    void* progressCtx) {
  Outcome outcome;
  for (size_t i = 0; i < paths.size(); ++i) {
    const auto& path = paths[i];
    bool directory = false;
    if (!deleteItem || isUntouchable(path)) {
      outcome.skipped++;
    } else if (!isDirectory(path, directory)) {
      outcome.done++;  // already gone (a key file deleted with its book)
    } else if (deleteItem(path, directory, deleteCtx) && !Storage.exists(path.c_str())) {
      outcome.done++;
    } else {
      LOG_ERR("FileBatch", "Could not delete %s", path.c_str());
      outcome.failed++;
    }
    if (progress) progress(i + 1, paths.size(), progressCtx);
  }
  LOG_INF("FileBatch", "Delete: %u done, %u skipped, %u failed", static_cast<unsigned>(outcome.done),
          static_cast<unsigned>(outcome.skipped), static_cast<unsigned>(outcome.failed));
  return outcome;
}

}  // namespace filebatch
