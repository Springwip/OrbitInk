#include "BookOrbitServerInfo.h"

#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>

namespace BookOrbitServerInfo {

bool load(Info& out) {
  out = Info{};
  if (!Storage.exists(PATH)) return false;
  auto file = Storage.open(PATH, O_RDONLY);
  if (!file) {
    LOG_ERR("SrvInfo", "Cannot open server info");
    return false;
  }
  char line[LINE_CAPACITY]{};
  const int read = file.read(line, sizeof(line) - 1);
  file.close();
  if (read <= 0) {
    LOG_ERR("SrvInfo", "Empty server info");
    return false;
  }
  line[read] = '\0';
  if (!parse(line, out)) {
    LOG_ERR("SrvInfo", "Unreadable server info");
    return false;
  }
  return true;
}

bool save(const Info& info) {
  char line[LINE_CAPACITY];
  const size_t length = format(info, line, sizeof(line));
  if (length == 0) {
    LOG_ERR("SrvInfo", "Server info line too long");
    return false;
  }
  // Rewritten only when something other than the time changed: one check per boot would
  // otherwise mean one card write per boot for nothing.
  Info previous;
  if (load(previous) && previous.hasVersionRoute == info.hasVersionRoute &&
      previous.sidecarState == info.sidecarState && previous.capabilityCount == info.capabilityCount &&
      strcmp(previous.plugin, info.plugin) == 0 && strcmp(previous.version, info.version) == 0) {
    return true;
  }
  if (!Storage.ensureDirectoryExists(ORBITINK_EXTRA_DIR)) {
    LOG_ERR("SrvInfo", "Cannot create folder");
    return false;
  }
  auto file = Storage.open(PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file) {
    LOG_ERR("SrvInfo", "Cannot write server info");
    file.close();
    return false;
  }
  const bool written = file.write(line, length) == length && file.sync();
  const bool closed = file.close();
  if (!written || !closed) LOG_ERR("SrvInfo", "Cannot save server info");
  return written && closed;
}

}  // namespace BookOrbitServerInfo
