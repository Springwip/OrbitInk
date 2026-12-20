#include "BookOrbitPositionMinter.h"

#include <Logging.h>

#include <algorithm>

#include "BookOrbitAnnotationStore.h"
#include "BookOrbitBookmarkStore.h"
#include "BookmarkStore.h"
#include "ChapterXPathResolver.h"
#include "ClippingStore.h"
#include "HighlightPositionResolver.h"

int BookOrbitPositionMinter::bookmarkPage(const float progress, const int pageCount) {
  return pageCount > 0 ? std::min(pageCount - 1, static_cast<int>(progress * static_cast<float>(pageCount) + 0.5f)) : 0;
}

std::string BookOrbitPositionMinter::resolveBookmarkPosition(const std::shared_ptr<Epub>& epub, const int spineIndex,
                                                             const std::optional<uint32_t> visibleTextOffset,
                                                             const uint16_t paragraphIndex) {
  std::string pos;
  if (visibleTextOffset) {
    pos = ChapterXPathResolver::findXPathForVisibleTextOffset(epub, spineIndex, *visibleTextOffset);
  }
  if (pos.empty() && paragraphIndex != UINT16_MAX) {
    pos = ChapterXPathResolver::findXPathForParagraph(epub, spineIndex, paragraphIndex);
  }
  return pos;
}

void BookOrbitPositionMinter::resolveHighlightPositions(const std::shared_ptr<Epub>& epub, const int spineIndex,
                                                        const uint16_t paragraphIndex, const std::string& highlightText,
                                                        std::string& pos0, std::string& pos1, std::string& sourceText) {
  if (!HighlightPositionResolver::findHighlightXPointers(epub, spineIndex, paragraphIndex, highlightText, pos0, pos1,
                                                         &sourceText)) {
    // Falling back to a paragraph-level range, which the server will resolve to nothing and
    // flag as repaired. Imprecise but visible beats a highlight that never syncs at all.
    pos0 = ChapterXPathResolver::findXPathForParagraph(epub, spineIndex, paragraphIndex);
    pos1 = pos0;
    LOG_ERR("BOA", "No precise position for highlight in spine %d paragraph %u; falling back to the paragraph",
            spineIndex, paragraphIndex);
  }
}

bool BookOrbitPositionMinter::bookmarkHasPosition(const Bookmark& bookmark,
                                                  const std::vector<BookOrbitBookmarkRecord>& records) {
  return std::any_of(records.begin(), records.end(), [&](const BookOrbitBookmarkRecord& record) {
    return record.timestamp == bookmark.timestamp && record.spineIndex == bookmark.spineIndex;
  });
}

bool BookOrbitPositionMinter::highlightCanTakePosition(const Clipping& clipping, const int spineIndex) {
  if (clipping.spineIndex != spineIndex || clipping.timestamp == 0) return false;
  return clipping.paragraphIndex != UINT16_MAX && !clipping.orphaned;
}

bool BookOrbitPositionMinter::highlightHasPosition(const Clipping& clipping,
                                                   const std::vector<BookOrbitAnnotationRecord>& records) {
  return std::any_of(records.begin(), records.end(),
                     [&](const BookOrbitAnnotationRecord& record) { return record.timestamp == clipping.timestamp; });
}
