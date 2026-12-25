#pragma once

#include <string>

// "<book>.key" files, written beside copy-protected books by earlier firmware.
// This firmware no longer opens those books, but the key still follows its book so that
// nothing on the card is lost.
namespace bookkey {

// Physical rename to an unoccupied path, carrying an EPUB's key file.
bool moveFile(const std::string& from, const std::string& to);
bool hasSidecar(const std::string& bookPath);

}  // namespace bookkey
