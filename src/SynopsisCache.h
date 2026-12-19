#pragma once

#include <cstdint>
#include <string>

/**
 * BookOrbit synopses kept on the card, so a book's detail shows the server's text offline
 * and the books downloaded from the catalog show it in place of their EPUB's own.
 *
 * Backed by /.orbitink/bookorbit_synopses.bin (see docs/file-formats.md): a header, then
 * kSlots fixed slots of one book each, its text bounded to synopsis_text::kMaxBytes
 * (4 KiB). A full cache replaces the least recently used book: each read and write stamps
 * its slot from a counter in the header. Book ids belong to one server: the file records
 * the configured server's CRC and is started again when it no longer matches. Nothing stays
 * in RAM between calls, and every caller runs on the main task.
 */
namespace SynopsisCache {
constexpr uint32_t kSlots = 16;

// The cached synopsis of this BookOrbit book, stamped as just used. False when there is none.
bool get(int64_t bookId, std::string& outText);
// Stores this book's synopsis (plain text, cut to the bound), replacing its earlier text or,
// once the cache is full, the least recently used book. An empty text is not stored.
bool put(int64_t bookId, const std::string& text);
}  // namespace SynopsisCache
