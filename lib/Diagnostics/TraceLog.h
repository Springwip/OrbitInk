#pragma once

#include <StoragePaths.h>

#include <cstddef>
#include <cstdint>

// File side of the Diagnostics detailed trace (src/diagnostics/Trace.h): a small line buffer
// that any task fills and only the main loop writes to the card, in batches, like the
// journal (DiagnosticsLog.h) but in its own pair of files, so a trace session never pushes
// the journal's own history out. Two files of 512 KB rotate under /.crosspoint/diagnostics/
// (trace.log, trace.1.log): about 1 MB in all, several hours of continuous tapping.
namespace TraceLog {

inline constexpr const char* PATH = ORBITINK_DATA_DIR "/diagnostics/trace.log";
inline constexpr const char* PATH_1 = ORBITINK_DATA_DIR "/diagnostics/trace.1.log";
inline constexpr uint32_t FILE_BYTES = 512u * 1024u;

// Main task. start() allocates the buffer (PSRAM when available); false when it could not,
// the failure being logged. stop() writes what is pending and frees it.
bool start();
void stop();
bool active();

// Any task. `line` is one complete line ending in '\n'; a line that does not fit in the
// buffer is dropped and counted, never waited for.
void push(const char* line, size_t length);

// Main loop, every iteration: writes the buffer when a batch is due (2 KB or 10 s).
void service();
// Writes everything pending now (before sleep, a restart or an export). Main task only.
bool flush();
// USB Drive owns the card: nothing is written until it returns.
void setStoragePaused(bool paused);
// Removes both files (pending lines are dropped first). Main task only.
bool clearFiles();

struct Status {
  bool active = false;
  uint64_t writtenBytes = 0;  // since the trace was started
  uint32_t droppedLines = 0;  // since the trace was started
};
Status status();

}  // namespace TraceLog
