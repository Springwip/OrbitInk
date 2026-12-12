#include "KeptPosition.h"

#include <FsHelpers.h>
#include <KOReaderCredentialStore.h>
#include <KOReaderSyncClient.h>
#include <Logging.h>

#include "BookOrbitDownloadIndex.h"
#include "BookSyncFile.h"
#include "SyncPending.h"
#include "SyncState.h"

namespace KeptPosition {
bool find(const std::string& bookPath, Offer& out) {
  // Cheapest checks first: most opens stop at the empty parked file.
  if (!FsHelpers::hasEpubExtension(bookPath) || SyncParked::empty() || !KOREADER_STORE.hasCredentials()) return false;
  SyncScope scope;
  // A book downloaded from BookOrbit was not kept out of sync on purpose.
  if (!SyncState::findPreparedCovering(bookPath, scope) && !BookOrbitDownloadIndex::hasPath(bookPath)) return false;
  out.document = BookSyncFile::documentId(bookPath);
  if (out.document.empty()) {
    LOG_ERR("SYNC", "No document id for kept position check: %s", bookPath.c_str());
    return false;
  }
  if (!SyncParked::find(out.document, out.entry)) return false;
  LOG_INF("SYNC", "Kept position %.4f from %s for %s", out.entry.percentage, out.entry.device, bookPath.c_str());
  return true;
}

void resolve(const std::string& bookPath, const Offer& offer, const bool pushLocal) {
  if (!SyncParked::remove(offer.document)) LOG_ERR("SYNC", "Cannot remove kept position: %s", bookPath.c_str());
  if (pushLocal) SyncPending::mark(bookPath, SyncPending::PROGRESS_BIT);
}

bool fetchForNewBook(const std::string& bookPath) {
  if (!FsHelpers::hasEpubExtension(bookPath) || !KOREADER_STORE.hasCredentials()) return false;
  const std::string document = BookSyncFile::documentId(bookPath);
  if (document.empty()) {
    LOG_ERR("SYNC", "No document id for the downloaded book: %s", bookPath.c_str());
    return false;
  }
  KOReaderProgress remote{};
  const KOReaderSyncClient::Error result = KOReaderSyncClient::getProgress(document, remote);
  if (result != KOReaderSyncClient::OK) {
    if (result != KOReaderSyncClient::NOT_FOUND) LOG_ERR("SYNC", "Remote position not fetched (error %d)", int(result));
    return false;
  }
  // The start of the book is where it opens anyway.
  if (remote.percentage <= 0.0f && !remote.position) return false;
  KOReaderProgressChange change;
  change.document = document;
  change.percentage = remote.percentage;
  change.progress = remote.progress;
  change.position = remote.position;
  change.device = remote.device;
  change.timestamp = remote.timestamp;
  if (!SyncParked::park(change)) {
    LOG_ERR("SYNC", "Cannot keep the remote position of %s", bookPath.c_str());
    return false;
  }
  LOG_INF("SYNC", "Kept remote position %.4f from %s for %s", remote.percentage, remote.device.c_str(),
          bookPath.c_str());
  return true;
}
}  // namespace KeptPosition
