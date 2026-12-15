#include "TraceLog.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>
#include <mutex>

#include "DiagnosticsLog.h"
#include "DiagnosticsRing.h"

namespace TraceLog {
namespace {

// A trace line is short (under 160 bytes) and a tap produces three to six of them, so 8 KB
// holds several seconds of steady tapping between two writes; 4 KB without PSRAM.
constexpr size_t RING_BYTES = 8 * 1024;
constexpr size_t RING_BYTES_INTERNAL = 4 * 1024;
constexpr size_t CHUNK_BYTES = 2048;
constexpr size_t FLUSH_THRESHOLD = 2 * 1024;
constexpr unsigned long FLUSH_INTERVAL_MS = 10 * 1000;

std::mutex ringMutex;
diag::LineRing ring;
HeapByteBuffer storage;
bool running = false;  // guarded by ringMutex
bool storagePaused = false;
unsigned long lastFlushMs = 0;
uint64_t writtenBytes = 0;
uint32_t droppedTotal = 0;

char* chunkBuffer() { return reinterpret_cast<char*>(storage.get()) + ring.capacity(); }

bool rotate() {
  if (Storage.exists(PATH_1) && !Storage.remove(PATH_1)) return false;
  return !Storage.exists(PATH) || Storage.rename(PATH, PATH_1);
}

}  // namespace

bool start() {
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    if (running) return true;
  }
  size_t ringBytes = RING_BYTES;
  storage = makePsramByteBufferNoThrow(RING_BYTES + CHUNK_BYTES);
  if (!storage) {
    ringBytes = RING_BYTES_INTERNAL;
    storage = makeHeapByteBufferNoThrow(RING_BYTES_INTERNAL + CHUNK_BYTES);
  }
  if (!storage) {
    LOG_ERR("TRC", "No memory for the trace buffer; trace stays off");
    return false;
  }
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    ring.attach(storage.get(), ringBytes);
    running = true;
  }
  writtenBytes = 0;
  droppedTotal = 0;
  lastFlushMs = millis();
  return true;
}

void stop() {
  if (!active()) return;
  flush();
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    running = false;
    ring.attach(nullptr, 0);
  }
  storage.reset();
}

bool active() {
  std::lock_guard<std::mutex> lock(ringMutex);
  return running;
}

void push(const char* line, const size_t length) {
  std::lock_guard<std::mutex> lock(ringMutex);
  if (!running) return;
  ring.push(line, length);
}

void service() {
  size_t pending;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    if (!running || storagePaused) return;
    pending = ring.used();
  }
  if (pending == 0) return;
  if (pending < FLUSH_THRESHOLD && millis() - lastFlushMs < FLUSH_INTERVAL_MS) return;
  flush();
}

bool flush() {
  uint32_t dropped;
  size_t pending;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    if (!running) return true;
    dropped = ring.dropped();
    ring.resetDropped();
    pending = ring.used();
  }
  lastFlushMs = millis();
  if (pending == 0 && dropped == 0) return true;
  if (storagePaused || !Storage.ready()) return false;
  droppedTotal += dropped;
  if (!Storage.ensureDirectoryExists(DiagnosticsLog::DIRECTORY)) return false;

  HalFile file = Storage.open(PATH, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) return false;
  if (file.size() + pending > FILE_BYTES) {
    file.close();
    if (!rotate()) return false;
    file = Storage.open(PATH, O_WRONLY | O_CREAT | O_APPEND);
    if (!file) return false;
  }
  bool ok = true;
  if (dropped > 0) {
    char note[64];
    const int length = snprintf(note, sizeof(note), "[%lu] trace: %lu lines dropped (buffer full)\n",
                                static_cast<unsigned long>(millis()), static_cast<unsigned long>(dropped));
    if (length > 0) {
      ok = file.write(note, static_cast<size_t>(length)) == static_cast<size_t>(length);
      writtenBytes += static_cast<size_t>(length);
    }
  }
  // Drain what was pending when the flush began, so a busy task cannot keep it writing.
  size_t budget = pending;
  char* chunk = chunkBuffer();
  while (ok && budget > 0) {
    size_t taken;
    {
      std::lock_guard<std::mutex> lock(ringMutex);
      taken = ring.popLines(chunk, budget < CHUNK_BYTES ? budget : CHUNK_BYTES);
    }
    if (taken == 0) break;
    budget = taken < budget ? budget - taken : 0;
    ok = file.write(chunk, taken) == taken;
    if (ok) writtenBytes += taken;
  }
  if (!file.close()) ok = false;
  return ok;
}

void setStoragePaused(const bool paused) { storagePaused = paused; }

bool clearFiles() {
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    if (running) {
      char* chunk = chunkBuffer();
      while (ring.popLines(chunk, CHUNK_BYTES) > 0) {
      }
      ring.resetDropped();
    }
  }
  bool ok = true;
  for (const char* path : {PATH, PATH_1}) {
    if (Storage.exists(path) && !Storage.remove(path)) ok = false;
  }
  writtenBytes = 0;
  droppedTotal = 0;
  return ok;
}

Status status() {
  Status s;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    s.active = running;
    s.droppedLines = droppedTotal + ring.dropped();
  }
  s.writtenBytes = writtenBytes;
  return s;
}

}  // namespace TraceLog
