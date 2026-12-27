#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "BookOrbitBookmarks.h"

class BookOrbitSyncReporter;
class Epub;
class GfxRenderer;

/**
 * One book's bookmarks exchange with BookOrbit, on the sync's one open session.
 *
 * The same phases as the highlights (see BookOrbitHighlightSync), with the identity
 * convention inverted (see BookOrbitBookmarks.h): applying a web bookmark MINTS a local
 * identity and reports it in the acknowledgment.
 *
 * epubPath and documentHash are the owning activity's, read at each step.
 */
class BookOrbitBookmarkSync {
 public:
  BookOrbitBookmarkSync(const std::string& epubPath, const std::string& documentHash)
      : epubPath(epubPath), documentHash(documentHash) {}

  // Copies the first batch to upload and builds the key set, before the exchange.
  void prepare(bool serverAcceptsSidecar);
  // Brings the server's changes down and uploads every bookmark waiting, one batch per request.
  void exchange(BookOrbitSyncReporter& reporter);

  bool hasIncoming() const { return !incomingBookmarks.empty(); }
  // Streams each received bookmark's chapter to place it, in the lent framebuffer (see
  // placeReceivedBookmark): no RenderLock may be held by the caller.
  void applyIncoming(const std::shared_ptr<Epub>& epub, GfxRenderer& renderer);

  uint16_t sent() const { return bookmarksSent; }
  uint16_t added() const { return bookmarksAdded; }
  uint16_t removed() const { return bookmarksRemoved; }
  bool changedAnything() const { return bookmarksSent > 0 || bookmarksAdded > 0 || bookmarksRemoved > 0; }
  // See BookOrbitHighlightSync::documentIncompatible().
  bool documentIncompatible() const { return incompatibleDocument; }

 private:
  // The web bookmarks the server converts only once asked, on the session already open.
  void receiveConverted(bool morePending);
  // Writes down that the server holds the first batch.
  void recordExchange() const;
  bool prepareNextBookmarkBatch(uint32_t watermark);
  // The batches after the first, on the session already open.
  void sendBacklog(BookOrbitSyncReporter& reporter);

  const std::string& epubPath;
  const std::string& documentHash;

  std::vector<BookOrbitBookmark> pendingBookmarks;
  uint32_t pendingBookmarkWatermark = 0;
  // Whether records are left above the batch in hand.
  bool moreBookmarksToSend = false;
  // Every bookmark waiting to go, counted by prepare() for the progress shown.
  size_t bookmarksToSend = 0;
  std::vector<BookOrbitAnnotationKey> pendingBookmarkKeys;
  bool pendingBookmarkKeysComplete = false;
  BookOrbitSidecarState pendingBookmarkSidecar = BookOrbitSidecarState::Unstated;
  bool bookmarkStoreUnmarked = false;
  // See BookOrbitBookmarkStore::isFirstVersion(). The store moves on after this exchange; when it
  // has been through one before, this exchange first asks the server for every bookmark again.
  bool firstVersionStore = false;
  bool recoveringReceived = false;
  std::vector<BookOrbitIncomingBookmark> incomingBookmarks;
  uint16_t bookmarksSent = 0;
  uint16_t bookmarksAdded = 0;
  uint16_t bookmarksRemoved = 0;
  bool incompatibleDocument = false;
};
