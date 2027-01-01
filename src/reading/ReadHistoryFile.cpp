#include "ReadHistoryFile.h"

#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>

namespace ReadHistoryFile {
namespace {
constexpr char HISTORY_FILE[] = "/reads.bin";
}  // namespace

ReadHistory::History read(const std::string& bookStateDir, bool* unreadable) {
  ReadHistory::History history;
  if (unreadable) *unreadable = false;
  if (bookStateDir.empty()) return history;
  const std::string path = bookStateDir + HISTORY_FILE;
  // Most books were read once: one exists() and no log line for them.
  if (!Storage.exists(path.c_str()) && !Storage.exists((path + ".bak").c_str())) return history;
  FsFile file;
  uint8_t raw[ReadHistory::MAX_SIZE];
  int length = -1;
  if (OwnedFileSwap::recover(path) && Storage.openFileForRead("READS", path.c_str(), file)) {
    length = file.read(raw, sizeof(raw));
    file.close();
  }
  if (unreadable) *unreadable = length < 0;
  if (length <= 0 || !ReadHistory::decode(raw, static_cast<size_t>(length), history)) {
    LOG_ERR("READS", "Unreadable read history %s", path.c_str());
  }
  return history;
}

bool write(const std::string& bookStateDir, const ReadHistory::History& history) {
  if (bookStateDir.empty()) return false;
  uint8_t raw[ReadHistory::MAX_SIZE];
  const size_t length = ReadHistory::encode(history, raw);
  return OwnedFileSwap::save("READS", bookStateDir + HISTORY_FILE, raw, length);
}

}  // namespace ReadHistoryFile
