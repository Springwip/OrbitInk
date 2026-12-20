#include "BookOrbitRecordFile.h"

#include <AtomicFile.h>
#include <Logging.h>

namespace bookorbit_record_file {
namespace {
const atomic_file::Operations OPS{
    nullptr,
    [](void*, const char* path) { return Storage.exists(path); },
    [](void*, const char* path) { return Storage.remove(path); },
    [](void*, const char* from, const char* to) { return Storage.rename(from, to); },
};

std::string temporaryPath(const std::string& path) { return path + ".tmp"; }
std::string backupPath(const std::string& path) { return path + ".bak"; }
}  // namespace

Read openForRead(const char* tag, const std::string& path, FsFile& file) {
  if (!atomic_file::recover(OPS, path.c_str(), backupPath(path).c_str())) {
    LOG_ERR(tag, "Could not restore the backup of %s", path.c_str());
    return Read::Failed;
  }
  if (!Storage.exists(path.c_str())) return Read::Absent;  // none yet: quiet
  if (!Storage.openFileForRead(tag, path, file)) {
    LOG_ERR(tag, "Store present but unreadable, left untouched: %s", path.c_str());
    return Read::Failed;
  }
  return Read::Ok;
}

bool beginWrite(const char* tag, const std::string& path, FsFile& file) {
  const std::string temporary = temporaryPath(path);
  if (Storage.openFileForWrite(tag, temporary, file)) return true;
  LOG_ERR(tag, "Failed to open %s for write", temporary.c_str());
  Storage.remove(temporary.c_str());
  return false;
}

bool finishWrite(const char* tag, const std::string& path, FsFile& file, const bool written) {
  const std::string temporary = temporaryPath(path);
  const bool synced = written && file.sync();
  const bool closed = file.close();
  if (synced && closed && atomic_file::publish(OPS, path.c_str(), temporary.c_str(), backupPath(path).c_str())) {
    return true;
  }
  LOG_ERR(tag, "Failed to save %s; the previous store is kept", path.c_str());
  Storage.remove(temporary.c_str());
  return false;
}
}  // namespace bookorbit_record_file
