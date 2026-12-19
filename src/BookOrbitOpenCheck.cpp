#include "BookOrbitOpenCheck.h"

#include <BookOrbitCredentialStore.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include "BookOrbitDownloadIndex.h"
#include "CrossPointState.h"
#include "SilentRestart.h"
#include "WifiCredentialStore.h"
#include "activities/reader/bookorbit/BookOrbitSyncMarkerFile.h"
#include "util/BookContentId.h"

bool BookOrbitOpenCheck::start(const std::string& bookPath) {
  if (!BOOKORBIT_STORE.getCheckOnOpen() || !BOOKORBIT_STORE.hasCredentials()) return false;
  if (!FsHelpers::hasEpubExtension(bookPath) || !Storage.exists(bookPath.c_str())) return false;
  if (WIFI_STORE.getCredentialCount() == 0) return false;
  // A book the server has never heard of would only lead to the upload offer.
  if (!BookOrbitDownloadIndex::hasPath(bookPath) &&
      BookOrbitSyncMarkerFile::read(BookContentId::bookStateDirName(bookPath)).timestamp <= 0) {
    return false;
  }
  // The network boot's sync reads the book to sync from the session state.
  APP_STATE.openEpubPath = bookPath;
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("BookOrbit", "Open check skipped: the session could not be saved");
    return false;
  }
  LOG_INF("BookOrbit", "Checking BookOrbit before opening %s", bookPath.c_str());
  return silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_SYNC, BOOKORBIT_SYNC_PAYLOAD_OPEN_CHECK);
}
