#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Epub;
struct Bookmark;
struct Clipping;
struct BookOrbitBookmarkRecord;
struct BookOrbitAnnotationRecord;

/**
 * The rules behind the BookOrbit positions the EPUB reader mints for bookmarks and highlights
 * (see BookOrbitBookmarkStore and BookOrbitAnnotationStore): which marks still need one, which
 * page a bookmark was made on, and how a position is resolved from the chapter's source.
 *
 * The reader keeps the orchestration that needs its state: the heap check, the framebuffer
 * loan the chapter walk runs under, the page recomposition after it, and the store writes.
 * Everything here works on an Epub and plain records, so it is testable without a reader.
 */
class BookOrbitPositionMinter {
 public:
  // How a position mint went: Skipped when there was nothing to do (or nothing that can be
  // done), Deferred when the heap was too short and the backfill should try again later, Done
  // when the chapter was walked -- which on the render task also means the framebuffer was lent
  // and the caller must recompose the page.
  enum class Outcome : uint8_t { Skipped, Deferred, Done };

  // The page a bookmark was made on. progress was page/pageCount when the bookmark was made, so
  // the rounding recovers the page exactly under the same layout.
  static int bookmarkPage(float progress, int pageCount);

  // The bookmarked page's position: the xpointer of its first visible codepoint when the section
  // knows that offset, else the bookmark's paragraph. Empty when neither resolves.
  static std::string resolveBookmarkPosition(const std::shared_ptr<Epub>& epub, int spineIndex,
                                             std::optional<uint32_t> visibleTextOffset, uint16_t paragraphIndex);

  // A highlight's xpointer pair, with the source's own text in sourceText when found. Falls back
  // to a paragraph-level range (pos0 == pos1, sourceText untouched) when the text is not found.
  static void resolveHighlightPositions(const std::shared_ptr<Epub>& epub, int spineIndex, uint16_t paragraphIndex,
                                        const std::string& highlightText, std::string& pos0, std::string& pos1,
                                        std::string& sourceText);

  // A bookmark already has a position when a record carries its timestamp and chapter.
  static bool bookmarkHasPosition(const Bookmark& bookmark, const std::vector<BookOrbitBookmarkRecord>& records);

  // A highlight in this chapter that a position can be minted for: dated, anchored to a
  // paragraph, and not orphaned (an orphaned highlight's chapter changed under it, so a
  // position minted now could land anywhere).
  static bool highlightCanTakePosition(const Clipping& clipping, int spineIndex);

  // A highlight already has a position when a record carries its timestamp.
  static bool highlightHasPosition(const Clipping& clipping, const std::vector<BookOrbitAnnotationRecord>& records);

  // The chapter each backfill last examined in this session; -1 before the first, and after a
  // deferral so the next page turn retries.
  int annotationBackfillSpine = -1;
  int bookmarkBackfillSpine = -1;
};
