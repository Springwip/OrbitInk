#pragma once

#include <string>

#include "util/ReadHistory.h"

// A book's earlier reads (ReadHistory.h), "reads.bin" in its content-keyed state folder, so it
// follows the book through moves, renames and cache clears. No readable file: a first read.
namespace ReadHistoryFile {

// bookStateDir is BookContentId::bookStateDir() or bookStateDirName(): empty reads as no history.
ReadHistory::History read(const std::string& bookStateDir);

bool write(const std::string& bookStateDir, const ReadHistory::History& history);

}  // namespace ReadHistoryFile
