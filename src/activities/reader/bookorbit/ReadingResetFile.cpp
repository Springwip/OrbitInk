#include "ReadingResetFile.h"

#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>

namespace ReadingResetFile {
namespace {
constexpr char RESET_FILE[] = "/reading_reset.bin";
}  // namespace

ReadingReset::Pending read(const std::string& bookStateDir) {
  if (bookStateDir.empty()) return {};
  const std::string path = bookStateDir + RESET_FILE;
  // The common case (no reset pending) costs one exists() and logs nothing.
  if (!Storage.exists(path.c_str()) && !Storage.exists((path + ".bak").c_str())) return {};
  if (!OwnedFileSwap::recover(path)) return {};
  FsFile file;
  if (!Storage.openFileForRead("RESET", path.c_str(), file)) return {};
  uint8_t raw[ReadingReset::RECORD_SIZE];
  const int length = file.read(raw, sizeof(raw));
  file.close();
  if (length <= 0) return {};
  return ReadingReset::decode(raw, static_cast<size_t>(length));
}

bool write(const std::string& bookStateDir, const int64_t resetTime) {
  if (bookStateDir.empty()) return false;
  uint8_t raw[ReadingReset::RECORD_SIZE];
  ReadingReset::encode(resetTime, raw);
  return OwnedFileSwap::save("RESET", bookStateDir + RESET_FILE, raw, sizeof(raw));
}

bool clear(const std::string& bookStateDir) {
  if (bookStateDir.empty()) return true;
  const std::string path = bookStateDir + RESET_FILE;
  bool ok = true;
  for (const std::string& candidate : {path, path + ".bak", path + ".tmp"}) {
    if (Storage.exists(candidate.c_str()) && !Storage.remove(candidate.c_str())) {
      LOG_ERR("RESET", "Could not remove %s", candidate.c_str());
      ok = false;
    }
  }
  return ok;
}

}  // namespace ReadingResetFile
