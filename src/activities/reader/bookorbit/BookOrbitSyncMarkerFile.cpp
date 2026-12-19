#include "BookOrbitSyncMarkerFile.h"

#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>

namespace BookOrbitSyncMarkerFile {
namespace {
constexpr char SYNC_MARKER_FILE[] = "/bookorbit_sync.bin";
}  // namespace

BookOrbitSmartSync::Marker read(const std::string& bookStateDir) {
  if (bookStateDir.empty()) return {};  // book not hashable: no history is the honest answer
  const std::string path = bookStateDir + SYNC_MARKER_FILE;
  // A save cut short leaves the previous marker in its .bak: put it back first.
  if (!OwnedFileSwap::recover(path)) return {};
  FsFile file;
  if (!Storage.openFileForRead("BookOrbit", path.c_str(), file)) return {};
  uint8_t raw[BookOrbitSmartSync::MARKER_SIZE];
  const int length = file.read(raw, sizeof(raw));
  file.close();
  if (length <= 0) return {};
  return BookOrbitSmartSync::decodeMarker(raw, static_cast<size_t>(length));
}

void write(const std::string& bookStateDir, const int64_t timestamp, const BookOrbitSmartSync::Position& position) {
  if (timestamp <= 0) return;        // nothing learned; keep whatever history exists
  if (bookStateDir.empty()) return;  // book not hashable: nowhere safe to write
  const std::string path = bookStateDir + SYNC_MARKER_FILE;
  uint8_t raw[BookOrbitSmartSync::MARKER_SIZE];
  BookOrbitSmartSync::encodeMarker(BookOrbitSmartSync::makeMarker(timestamp, position), raw);
  // Written beside the marker, then swapped in: the previous marker stays whole until the
  // new one is, so a power cut never leaves a book without its sync history.
  if (!OwnedFileSwap::save("BookOrbit", path, raw, sizeof(raw)))
    LOG_ERR("BookOrbit", "Could not write sync marker %s", path.c_str());
}

}  // namespace BookOrbitSyncMarkerFile
