#pragma once

#include <cstddef>
#include <cstdint>

#include "DiagnosticsText.h"

// OrbitInk Diagnostics journal: an optional copy of the firmware log on the SD card.
//
// Off by default. When on, every formatted log line at or under the chosen level is
// copied into a 16 KB buffer (PSRAM when available) by the task that logged it; only the
// main loop writes the buffer to the card, in batches (4 KB or every 30 s, and before
// sleep), so logging never waits on the SD card and the card sees a few appends per
// minute. Files rotate under /.crosspoint/diagnostics/ (system.log, system.1.log,
// system.2.log), bounded by the chosen total size. Each line is prefixed with its
// category; anonymization rewrites personal data before it reaches the card.
namespace DiagnosticsLog {

inline constexpr const char* DIRECTORY = "/.crosspoint/diagnostics";
inline constexpr const char* LOG_PATH = "/.crosspoint/diagnostics/system.log";
inline constexpr const char* LOG_PATH_1 = "/.crosspoint/diagnostics/system.1.log";
inline constexpr const char* LOG_PATH_2 = "/.crosspoint/diagnostics/system.2.log";

// Values of the persisted "diagLogLevel" setting. Debug lines exist only in builds
// compiled with LOG_LEVEL >= 2; release builds offer Errors and Info.
enum class Level : uint8_t { Errors = 0, Info = 1, Debug = 2 };

// Values of the persisted "diagLogSize" setting: total size of the three files.
inline constexpr uint32_t SIZE_CHOICES_BYTES[] = {256u * 1024u, 1024u * 1024u, 4u * 1024u * 1024u};
inline constexpr uint8_t SIZE_CHOICE_COUNT = sizeof(SIZE_CHOICES_BYTES) / sizeof(SIZE_CHOICES_BYTES[0]);

struct Config {
  bool enabled = false;
  Level level = Level::Info;
  uint8_t sizeChoice = 1;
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
