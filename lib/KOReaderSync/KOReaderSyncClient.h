#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// What BookOrbit's KOReader-compatible API shares with the KOReader sync protocol.

/**
 * A reading position on the server, in KOReader's own format.
 */
struct KOReaderProgress {
  std::string document;  // Document hash
  std::string progress;  // XPath-like progress string
  float percentage;      // Progress percentage (0.0 to 1.0)
  std::string device;    // Device name
  std::string deviceId;  // Device ID
  int64_t timestamp;     // Unix timestamp of last update
};

class KOReaderSyncClient {
 public:
  enum Error {
    OK = 0,
    NO_CREDENTIALS,
    NETWORK_ERROR,
    AUTH_FAILED,
    SERVER_ERROR,
    JSON_ERROR,
    NOT_FOUND,
    INVALID_AUTH_RESPONSE,
    LOW_MEMORY,
  };

  // This reader's own device id ("crossink-<mac>"), also the owner of its saved
  // statistics: it must never change.
  static bool readerId(char* out, size_t capacity);
};
