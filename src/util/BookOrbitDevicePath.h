#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

/**
 * Turns the `devicePath` BookOrbit returns for a catalog file into a relative SD
 * path the catalog downloads into.
 *
 * BookOrbit renders the account's KOReader file naming template (or this device's
 * override) server-side and ships the result with the book detail, so the firmware
 * needs no template engine: it only has to make the rendered path safe to write.
 * The server already sanitizes each segment for cross-platform filesystems, but the
 * value arrives over the network and becomes a path this firmware creates, so it is
 * re-validated here — traversal segments dropped, every segment through the app's
 * own filename sanitizer, nesting depth and total length bounded.
 */
namespace BookOrbitDevicePath {

// Bytes allowed for the whole relative path: folders are shed, deepest first, until
// the path fits. SdFat opens by full path, so this leaves room for the configured
// download folder inside a workable path budget.
constexpr size_t MAX_RELATIVE_PATH_BYTES = 180;

// No bound on the number of folders (sanitizeRelativePath's default).
constexpr size_t ANY_FOLDER_COUNT = SIZE_MAX;

/**
 * Returns the sanitized relative path, without a leading slash
 * ("Sprawl/Sprawl - 01 - William Gibson - Neuromancer.epub"), or an empty string
 * when nothing usable remains — the caller then falls back to its own naming.
 */
std::string sanitizeRelativePath(const std::string& devicePath, size_t maxFolders = ANY_FOLDER_COUNT);

/**
 * How many folders a template may add below `downloadFolder` ("/Books" allows 4) so the
 * book stays within the Library's scan depth (library::LIBRARY_MAX_DEPTH). Deeper
 * folders are shed like overlong ones; a book placed deeper would download fine but
 * never appear in the Library.
 */
size_t foldersAllowedBelow(const std::string& downloadFolder);

/**
 * Where a catalog download of a book lands, relative to the download folder and with a
 * leading slash: the sanitized devicePath, or "/Title - Author.epub" (this firmware's
 * naming before servers sent one) when the server gave none.
 */
std::string catalogFilename(const std::string& devicePath, const std::string& title, const std::string& author,
                            size_t maxFolders = ANY_FOLDER_COUNT);

/**
 * The absolute SD path a catalog download of a book lands at inside `downloadFolder`:
 * catalogFilename() with the folders the Library can still reach from there.
 */
std::string catalogDestination(const std::string& downloadFolder, const std::string& devicePath,
                               const std::string& title, const std::string& author);

}  // namespace BookOrbitDevicePath
