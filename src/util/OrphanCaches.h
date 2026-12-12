#pragma once

#include <cstdint>

// Caches of EPUB books that are no longer on the card: a book deleted or moved outside the
// reader leaves its /.crosspoint/epub_<hash> folder behind, chapter layouts and cover
// thumbnails included. A cache counts as orphan only when its progress-path.bin names a
// book that is gone; caches without that record (XTC, TXT, books never opened since
// paths were recorded) are left alone.
namespace OrphanCaches {
struct Summary {
  uint16_t books = 0;   // orphan caches that still hold derived files
  uint64_t bytes = 0;   // size of those derived files
  uint16_t failed = 0;  // caches that could not be read or cleaned
};

// Counts the orphan caches and what freeing them would give. Reads the card only.
bool scan(Summary& out);

// Frees the derived files of every orphan cache: progress, statistics, sync state,
// dictionary history and reader settings stay, so a book copied back resumes where it was.
bool clean(Summary& out);
}  // namespace OrphanCaches
