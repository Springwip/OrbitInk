#pragma once

#include <string>

#include "util/ReadHistory.h"

// A book's earlier reads (ReadHistory.h), "reads.bin" in its content-keyed state folder, so it
// follows the book through moves, renames and cache clears. No file, or a damaged one: a first read.
namespace ReadHistoryFile {

// bookStateDir is BookContentId::bookStateDir() or bookStateDirName(): empty reads as no history.
// unreadable is set when the file is there and the card does not give it: writing would lose it.
ReadHistory::History read(const std::string& bookStateDir, bool* unreadable = nullptr);

bool write(const std::string& bookStateDir, const ReadHistory::History& history);

}  // namespace ReadHistoryFile
