#pragma once

#include <StoragePaths.h>

#include <cstddef>
#include <cstdint>

#include "DiagnosticsText.h"

// OrbitInk Diagnostics journal: an optional copy of the firmware log on the SD card.
//
// Off by default. When on, every formatted log line the build produces (errors and info
// in a release build) is copied into a 16 KB buffer (PSRAM when available) by the task that logged it; only the
// main loop writes the buffer to the card, in batches (4 KB or every 30 s, and before
// sleep), so logging never waits on the SD card and the card sees a few appends per
// minute. Files rotate under /.crosspoint/diagnostics/ (system.log, system.1.log,
// system.2.log), 4 MB in all. Each line is prefixed with its
// category; anonymization rewrites personal data before it reaches the card.
namespace DiagnosticsLog {

inline constexpr const char* DIRECTORY = ORBITINK_DATA_DIR "/diagnostics";
inline constexpr const char* LOG_PATH = ORBITINK_DATA_DIR "/diagnostics/system.log";
inline constexpr const char* LOG_PATH_1 = ORBITINK_DATA_DIR "/diagnostics/system.1.log";
inline constexpr const char* LOG_PATH_2 = ORBITINK_DATA_DIR "/diagnostics/system.2.log";

// Total size of the three files: about 42 hours awake at the ~97 KB an hour an EEGO A4
// journal measured (errors and info).
inline constexpr uint32_t TOTAL_BYTES = 4u * 1024u * 1024u;

struct Config {
  bool enabled = false;
  bool anonymize = true;
};

struct Status {
  bool active = false;         // the journal is collecting lines
  bool psramBuffer = false;    // its buffer lives in PSRAM
  bool storagePaused = false;  // USB Drive owns the card
  uint32_t bufferBytes = 0;
  uint32_t pendingBytes = 0;
  uint32_t droppedLines = 0;  // since the journal was enabled
  uint32_t flushes = 0;
  uint32_t failedFlushes = 0;
  uint64_t writtenBytes = 0;  // since the journal was enabled
  uint32_t errorsByCategory[static_cast<size_t>(diag::Category::Count)]{};
};

// Main task. Enabling allocates the buffer and installs the log sink; disabling writes
// what is pending, removes the sink and frees the buffer. Returns false when enabling
// could not allocate (the journal then stays off and the failure is logged).
bool apply(const Config& config);
const Config& config();

// Main loop, every iteration: writes the buffer when a batch is due. Cheap otherwise.
void service();
// Writes everything pending now (before sleep, a restart or an export). Main task only.
bool flush();
// USB Drive hands the card to the computer: nothing may be written until it returns.
void setStoragePaused(bool paused);
// Removes the journal files (the buffer is emptied first). Main task only.
bool clearFiles();

Status status();

}  // namespace DiagnosticsLog
