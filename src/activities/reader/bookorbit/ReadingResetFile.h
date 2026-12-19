#pragma once

#include <cstdint>
#include <string>

#include "util/ReadingReset.h"

/**
 * The pending "reset reading" record of a book (ReadingReset.h): one 12-byte file beside
 * the BookOrbit sync marker, in the book's content-keyed state folder, so it follows the
 * book through moves and renames. Written by the reset, removed by the first sync that
 * settles it. No readable record means no pending reset.
 */
namespace ReadingResetFile {

// bookStateDir is BookContentId::bookStateDir(): empty when the book is not hashable.
ReadingReset::Pending read(const std::string& bookStateDir);

// resetTime is a trusted epoch (trustedtime::trustedNow()), 0 when the clock is unknown.
bool write(const std::string& bookStateDir, int64_t resetTime);

// Removes the record and its swap siblings. Missing files are success.
bool clear(const std::string& bookStateDir);

}  // namespace ReadingResetFile
