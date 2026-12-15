#pragma once

#include <StoragePaths.h>

#include <cstddef>

struct SyncLogEntry;

// Foreground sync diagnostics only. Never pass server URLs, headers, payloads,
// book names or server-provided messages to this log.
namespace SyncLog {
inline constexpr const char* PATH = ORBITINK_EXTRA_DIR "/sync.log";
inline constexpr const char* PREVIOUS_PATH = ORBITINK_EXTRA_DIR "/sync.previous.log";
inline constexpr size_t MAX_BYTES = 64 * 1024;
bool record(const char* method, const char* endpoint, int httpCode, const char* outcome);
// Reads up to `max` entries from the last `tailBytes` of the log, newest first. Returns the
// count: 0 when there is no log yet, -1 when the read buffer could not be allocated.
int readRecent(SyncLogEntry* out, int max, size_t tailBytes);

// Declared before request resources so the log is written after their cleanup.
class Request {
 public:
  Request(const char* method, const char* endpoint, int& httpCode)
      : method(method), endpoint(endpoint), httpCode(httpCode) {
    httpCode = 0;
  }
  ~Request() { record(method, endpoint, httpCode, outcome); }
  void finish(const char* value) { outcome = value; }

 private:
  const char* method;
  const char* endpoint;
  int& httpCode;
  const char* outcome = "incomplete";
};
}  // namespace SyncLog
