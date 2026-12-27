#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Moves and deletes several files and folders chosen in the file browser.
//
// Every book moves on its own through the caller's move function, which keeps its
// reading position, statistics, bookmarks, BookOrbit identifiers and Library series
// with it (BookMoveUtils::renameFilePreservingBookState on the device). A folder is
// therefore moved file by file into a folder of the same name, then removed once
// empty: a power cut in the middle leaves some books at the old place and some at
// the new one, each with its own state, and running the same move again finishes
// it (an existing destination folder is merged, a file already there is left alone).
namespace filebatch {

// Hidden entries (a name starting with '.'), the card's system folders and the
// credential stores are never selected, moved, deleted or used as a destination,
// even with Show Hidden Files on.
bool isUntouchable(const std::string& path);

enum class Destination : uint8_t {
  Ok,
  Untouchable,      // hidden or system folder
  SameFolder,       // the items are already there
  InsideSelection,  // a selected folder or one of its subfolders
};

// paths: absolute, folders without a trailing slash. sourceFolder: where they are listed.
Destination checkDestination(const std::vector<std::string>& paths, const std::string& sourceFolder,
                             const std::string& destination);

struct Outcome {
  uint16_t done = 0;     // items completely moved or deleted
  uint16_t skipped = 0;  // left untouched: protected, name taken, too deep, too large
  uint16_t partial = 0;  // folders whose content was moved only in part
  uint16_t failed = 0;   // items the card refused to move or delete
  bool allDone(const size_t count) const { return done == count; }
};

// Moves one file to an unused path, carrying whatever belongs to it. Returns false
// when the file stays at its old path.
using MoveFileFn = bool (*)(const std::string& from, const std::string& to, void* ctx);
// Called after each item with (items finished, items total).
using ProgressFn = void (*)(size_t finished, size_t total, void* ctx);

// Folders deeper than this many entries (files and subfolders together) are left
// in place rather than half-listed in RAM (PSRAM on both readers).
inline constexpr size_t MAX_TREE_ENTRIES = 2000;

Outcome moveItems(const std::vector<std::string>& paths, const std::string& destination, MoveFileFn moveFile,
                  void* moveCtx, ProgressFn progress = nullptr, void* progressCtx = nullptr);

// Deletes one item (file or folder, with its reading data). Returns false when it stays.
using DeleteFn = bool (*)(const std::string& path, bool directory, void* ctx);

Outcome deleteItems(const std::vector<std::string>& paths, DeleteFn deleteItem, void* deleteCtx,
                    ProgressFn progress = nullptr, void* progressCtx = nullptr);

// Books among the items, those inside selected folders included, for the delete
// confirmation. capped: a folder too large to list was left out of the count.
using IsBookFn = bool (*)(const std::string& name);
size_t countBooks(const std::vector<std::string>& paths, IsBookFn isBook, bool& capped);

}  // namespace filebatch
