#include "DiagnosticsLog.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>

#include "DiagnosticsRing.h"

namespace DiagnosticsLog {
namespace {

// One allocation holds the ring and the flush scratch: the ring takes lines from any task,
// the scratch is used by the main loop only, outside the lock.
constexpr size_t RING_BYTES = 16 * 1024;
// Without PSRAM (simulator, or PSRAM exhausted) a smaller internal-RAM ring still works;
// bursts beyond it are dropped and counted rather than taking more internal heap.
constexpr size_t RING_BYTES_INTERNAL = 4 * 1024;
constexpr size_t CHUNK_BYTES = 2048;  // lines taken from the ring per write
constexpr size_t LINE_BYTES = 384;    // one sanitized line: 256-byte log line + placeholders + category
constexpr size_t FLUSH_THRESHOLD = 4 * 1024;
constexpr unsigned long FLUSH_INTERVAL_MS = 30 * 1000;
constexpr size_t ROTATED_FILES = 3;

std::mutex ringMutex;
diag::LineRing ring;
HeapByteBuffer storage;
bool active = false;              // guarded by ringMutex
Level activeLevel = Level::Info;  // guarded by ringMutex
Config current;
bool psram = false;
bool storagePaused = false;
unsigned long lastFlushMs = 0;
uint32_t flushes = 0;
uint32_t failedFlushes = 0;
uint64_t writtenBytes = 0;
uint32_t droppedTotal = 0;
uint32_t errorsByCategory[static_cast<size_t>(diag::Category::Count)]{};

char* chunkBuffer() { return reinterpret_cast<char*>(storage.get()) + ring.capacity(); }
char* lineBuffer() { return chunkBuffer() + CHUNK_BYTES; }

int levelRank(const char* level) {
  if (level[0] == 'E') return 0;
  if (level[0] == 'I') return 1;
  return 2;
}

void sink(const char* level, const char*, const char* line) {
  const size_t length = strnlen(line, 256);
  std::lock_guard<std::mutex> lock(ringMutex);
  if (!active || levelRank(level) > static_cast<int>(activeLevel)) return;
  // logPrintf cuts lines at its 256-byte buffer, newline included: terminate those here.
  ring.push(line, length, length > 0 && line[length - 1] != '\n');
}

uint32_t perFileLimit() {
  const uint8_t choice = current.sizeChoice < SIZE_CHOICE_COUNT ? current.sizeChoice : 1;
  return SIZE_CHOICES_BYTES[choice] / ROTATED_FILES;
}

bool rotate() {
  if (Storage.exists(LOG_PATH_2) && !Storage.remove(LOG_PATH_2)) return false;
  if (Storage.exists(LOG_PATH_1) && !Storage.rename(LOG_PATH_1, LOG_PATH_2)) return false;
  return !Storage.exists(LOG_PATH) || Storage.rename(LOG_PATH, LOG_PATH_1);
}

// Turns raw ring lines into journal lines ("CATG [ms] [LVL] [ORIGIN] message") and appends
// them to `file`. Returns false on a short write.
bool writeChunk(HalFile& file, const char* chunk, size_t length, size_t& written) {
  char* out = lineBuffer();
  size_t start = 0;
  while (start < length) {
    const char* nl = static_cast<const char*>(memchr(chunk + start, '\n', length - start));
    const size_t lineLength = nl ? static_cast<size_t>(nl - (chunk + start)) + 1 : length - start;
    const char* line = chunk + start;
    start += lineLength;

    diag::ParsedLine parsed;
    const bool structured = diag::parseLine(line, lineLength, parsed);
    char messageCopy[96];
    const char* message = "";
    if (structured) {
      const size_t messageLength = static_cast<size_t>(line + lineLength - parsed.message);
      const size_t copy = messageLength < sizeof(messageCopy) - 1 ? messageLength : sizeof(messageCopy) - 1;
      memcpy(messageCopy, parsed.message, copy);
      messageCopy[copy] = '\0';
      message = messageCopy;
    }
    char origin[24] = "";
    if (structured) {
      const size_t copy = parsed.originLength < sizeof(origin) - 1 ? parsed.originLength : sizeof(origin) - 1;
      memcpy(origin, parsed.origin, copy);
      origin[copy] = '\0';
    }
    const diag::Category category = diag::categorize(structured ? origin : nullptr, message);
    if (structured && parsed.level[0] == 'E') ++errorsByCategory[static_cast<size_t>(category)];

    const char* code = diag::categoryCode(category);
    memcpy(out, code, 4);
    out[4] = ' ';
    size_t outLength;
    if (current.anonymize) {
      outLength = 5 + diag::sanitizeLine(structured ? parsed.origin : nullptr, structured ? parsed.originLength : 0,
                                         line, lineLength, out + 5, LINE_BYTES - 5);
    } else {
      const size_t copy = lineLength < LINE_BYTES - 6 ? lineLength : LINE_BYTES - 6;
      memcpy(out + 5, line, copy);
      outLength = 5 + copy;
    }
    if (file.write(out, outLength) != outLength) return false;
    written += outLength;
  }
  return true;
}

}  // namespace

bool apply(const Config& config) {
  const bool wasActive = active;
  const bool turningOn = config.enabled && !wasActive;
  const bool turningOff = !config.enabled && wasActive;
  if (turningOff) {
    flush();
    setLogSink(nullptr);
    {
      std::lock_guard<std::mutex> lock(ringMutex);
      active = false;
      ring.attach(nullptr, 0);
    }
    storage.reset();
    current = config;
    LOG_INF("DIAG", "Journal off");
    return true;
  }
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    activeLevel = config.level;
  }
  current = config;
  if (!turningOn) return true;

  psram = true;
  size_t ringBytes = RING_BYTES;
  storage = makePsramByteBufferNoThrow(RING_BYTES + CHUNK_BYTES + LINE_BYTES);
  if (!storage) {
    psram = false;
    ringBytes = RING_BYTES_INTERNAL;
    storage = makeHeapByteBufferNoThrow(RING_BYTES_INTERNAL + CHUNK_BYTES + LINE_BYTES);
  }
  if (!storage) {
    LOG_ERR("DIAG", "No memory for the journal buffer; journal stays off");
    current.enabled = false;
    return false;
  }
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    ring.attach(storage.get(), ringBytes);
    active = true;
  }
  droppedTotal = 0;
  lastFlushMs = millis();
  setLogSink(&sink);
  LOG_INF("DIAG", "Journal on: level %u, %lu KB, %s buffer %u B", static_cast<unsigned>(config.level),
          static_cast<unsigned long>(SIZE_CHOICES_BYTES[config.sizeChoice < SIZE_CHOICE_COUNT ? config.sizeChoice : 1] /
                                     1024),
          psram ? "PSRAM" : "internal", static_cast<unsigned>(ringBytes));
  return true;
}

const Config& config() { return current; }

void service() {
  if (!active || storagePaused) return;
  size_t pending;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    pending = ring.used();
  }
  if (pending == 0) return;
  if (pending < FLUSH_THRESHOLD && millis() - lastFlushMs < FLUSH_INTERVAL_MS) return;
  flush();
}

bool flush() {
  if (!active || !storage) return true;
  lastFlushMs = millis();
  if (storagePaused || !Storage.ready()) return false;
  uint32_t dropped;
  size_t pending;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    dropped = ring.dropped();
    ring.resetDropped();
    pending = ring.used();
  }
  if (pending == 0 && dropped == 0) return true;
  droppedTotal += dropped;
  ++flushes;

  if (!Storage.ensureDirectoryExists(DIRECTORY)) {
    ++failedFlushes;
    return false;
  }
  HalFile file = Storage.open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND);
  if (!file) {
    ++failedFlushes;
    return false;
  }
  if (file.size() + pending > perFileLimit()) {
    file.close();
    if (!rotate()) {
      ++failedFlushes;
      return false;
    }
    file = Storage.open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND);
    if (!file) {
      ++failedFlushes;
      return false;
    }
  }

  bool ok = true;
  size_t written = 0;
  if (dropped > 0) {
    char note[80];
    const int length = snprintf(note, sizeof(note), "DIAG [%lu] [ERR] [DIAG] %lu lines dropped (buffer full)\n",
                                static_cast<unsigned long>(millis()), static_cast<unsigned long>(dropped));
    if (length > 0) {
      ok = file.write(note, static_cast<size_t>(length)) == static_cast<size_t>(length);
      written += static_cast<size_t>(length);
    }
  }
  // Drain at most what was pending when the flush began, so a chatty task cannot keep
  // the main loop writing forever.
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
    ok = writeChunk(file, chunk, taken, written);
  }
  if (!file.close()) ok = false;
  writtenBytes += written;
  if (!ok) ++failedFlushes;
  return ok;
}

void setStoragePaused(const bool paused) { storagePaused = paused; }

bool clearFiles() {
  if (active) {
    std::lock_guard<std::mutex> lock(ringMutex);
    char* chunk = chunkBuffer();
    while (ring.popLines(chunk, CHUNK_BYTES) > 0) {
    }
    ring.resetDropped();
  }
  bool ok = true;
  for (const char* path : {LOG_PATH, LOG_PATH_1, LOG_PATH_2}) {
    if (Storage.exists(path) && !Storage.remove(path)) ok = false;
  }
  for (auto& count : errorsByCategory) count = 0;
  writtenBytes = 0;
  droppedTotal = 0;
  return ok;
}

Status status() {
  Status s;
  {
    std::lock_guard<std::mutex> lock(ringMutex);
    s.active = active;
    s.bufferBytes = static_cast<uint32_t>(ring.capacity());
    s.pendingBytes = static_cast<uint32_t>(ring.used());
    s.droppedLines = droppedTotal + ring.dropped();
  }
  s.psramBuffer = s.active && psram;
  s.storagePaused = storagePaused;
  s.flushes = flushes;
  s.failedFlushes = failedFlushes;
  s.writtenBytes = writtenBytes;
  memcpy(s.errorsByCategory, errorsByCategory, sizeof(errorsByCategory));
  return s;
}

}  // namespace DiagnosticsLog
