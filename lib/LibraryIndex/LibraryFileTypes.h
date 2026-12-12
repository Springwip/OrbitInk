#pragma once

#include <FsHelpers.h>

#include <string>

namespace library {
// Bit 2 belonged to XTC books (removed); keep the other values, they are stored in the index.
enum FileType : uint8_t { FileEpub = 1, FileTxt = 4, FileMarkdown = 8 };

inline uint8_t fileTypeFor(const std::string& name) {
  if (FsHelpers::checkFileExtension(name, ".epub")) return FileEpub;
  if (FsHelpers::checkFileExtension(name, ".txt")) return FileTxt;
  if (FsHelpers::checkFileExtension(name, ".md")) return FileMarkdown;
  return 0;
}
}  // namespace library
