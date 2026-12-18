#include "BookOrbitRemotePosition.h"

#include <Epub.h>
#include <Logging.h>

#include <algorithm>
#include <string>

#include "Epub/EpubRenderMode.h"
#include "Epub/Section.h"
#include "activities/reader/EpubReaderActivity.h"

namespace BookOrbitRemotePosition {

CrossPointPosition toLocal(const std::shared_ptr<Epub>& epub, GfxRenderer& renderer, const KOReaderProgress& remote,
                           const int currentSpineIndex, const int totalPagesInSpine) {
  KOReaderPosition koPos = {remote.progress, remote.percentage};
  CrossPointPosition remotePosition = ProgressMapper::toCrossPoint(epub, koPos, currentSpineIndex, totalPagesInSpine);

  // Refine page using section cache LUTs: visible text offset first, then li index, anchor
  // or paragraph index. The offset is exact: a page that starts inside a paragraph goes out
  // as that paragraph plus a character offset, and the paragraph LUT alone gives the page
  // where the paragraph starts, one page early (A4 logs N3: 31 -> 30, 19 -> 18). The
  // KOReader sync path already refines this way (KOReaderSyncActivity).
  if (remotePosition.hasVisibleTextOffset || remotePosition.hasLiIndex || remotePosition.xpathAnchorId[0] != '\0' ||
      remotePosition.hasParagraphIndex) {
    // The book's own render mode picks its section cache, as the reader and the KOReader
    // sync path do: with Balanced or Light the default cache does not exist.
    const auto renderMode = static_cast<EpubRenderMode>(EpubReaderActivity::loadBookRenderMode(*epub));
    Section tempSection(epub, remotePosition.spineIndex, renderer, sectionCacheSuffixForRenderMode(renderMode));
    bool refined = false;
    if (remotePosition.hasVisibleTextOffset) {
      const auto contentPage = tempSection.getPageForVisibleTextOffset(remotePosition.visibleTextOffset, true);
      if (contentPage.has_value()) {
        LOG_DBG("BookOrbit", "Visible offset %lu -> page %d (was %d)",
                static_cast<unsigned long>(remotePosition.visibleTextOffset), *contentPage, remotePosition.pageNumber);
        remotePosition.pageNumber = *contentPage;
        refined = true;
      } else {
        LOG_DBG("BookOrbit", "Visible offset %lu is beyond the cached section watermark",
                static_cast<unsigned long>(remotePosition.visibleTextOffset));
      }
    }
    if (!refined && remotePosition.hasLiIndex) {
      const auto liPage = tempSection.getPageForListItemIndex(remotePosition.liIndex);
      if (liPage.has_value()) {
        LOG_DBG("BookOrbit", "Li index %u -> page %d (was %d)", remotePosition.liIndex, *liPage,
                remotePosition.pageNumber);
        remotePosition.pageNumber = *liPage;
        refined = true;
      } else {
        LOG_DBG("BookOrbit", "Li index %u not found in section LUT", remotePosition.liIndex);
      }
    }
    if (!refined && remotePosition.xpathAnchorId[0] != '\0') {
      const auto anchorPage = tempSection.getPageForAnchor(std::string(remotePosition.xpathAnchorId));
      if (anchorPage.has_value()) {
        LOG_DBG("BookOrbit", "Anchor '%s' -> page %d (was %d)", remotePosition.xpathAnchorId, *anchorPage,
                remotePosition.pageNumber);
        remotePosition.pageNumber = *anchorPage;
        refined = true;
      } else {
        LOG_DBG("BookOrbit", "Anchor '%s' not found in section cache", remotePosition.xpathAnchorId);
      }
    }
    if (!refined && remotePosition.hasParagraphIndex) {
      const auto paragraphPage = tempSection.getPageForParagraphIndex(remotePosition.paragraphIndex);
      const auto nextParagraphPage = tempSection.getPageForParagraphIndex(remotePosition.paragraphIndex + 1);
      if (paragraphPage.has_value()) {
        int refinedPage = std::max(remotePosition.pageNumber, static_cast<int>(*paragraphPage));
        if (nextParagraphPage.has_value()) {
          const int lutSpan = static_cast<int>(*nextParagraphPage) - static_cast<int>(*paragraphPage);
          if (lutSpan > 0 && refinedPage >= static_cast<int>(*nextParagraphPage)) {
            refinedPage = static_cast<int>(*nextParagraphPage) - 1;
          }
        }
        LOG_DBG("BookOrbit", "Paragraph %u -> LUT page %d, intra page %d, using %d", remotePosition.paragraphIndex,
                *paragraphPage, remotePosition.pageNumber, refinedPage);
        remotePosition.pageNumber = refinedPage;
      } else {
        LOG_DBG("BookOrbit", "Paragraph %u not found in section LUT", remotePosition.paragraphIndex);
      }
    }
  }
  return remotePosition;
}

float localPercent(const Epub& epub, const CrossPointPosition& position) {
  const float intra = position.totalPages > 1
                          ? static_cast<float>(position.pageNumber) / static_cast<float>(position.totalPages - 1)
                          : 0.0f;
  return epub.calculateProgress(position.spineIndex, intra);
}

}  // namespace BookOrbitRemotePosition
