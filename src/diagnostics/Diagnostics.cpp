#include "Diagnostics.h"

#include <AppVersion.h>
#include <Arduino.h>
#include <BoardConfig.h>
#include <CardWrites.h>
#include <DiagnosticsMetrics.h>
#include <DiagnosticsText.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <PowerSummary.h>
#include <StoragePaths.h>
#include <SyncLog.h>
#include <TraceLog.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "BookOrbitCredentialStore.h"
#include "BookOrbitStatsQueue.h"
#include "CrossPointSettings.h"
#include "Trace.h"
#include "util/BatteryDiagnosticLog.h"
#include "util/CardSpace.h"

#if !defined(SIMULATOR)
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#if FREEINK_DEVICE_EEGO_A4
#include <TouchLineWatch.h>
#include <nvs.h>
#endif
#endif

namespace Diagnostics {
namespace {

constexpr size_t POWER_ROTATE_BYTES = 96 * 1024;    // BatteryDiagnosticLog stops appending at 128 KB
constexpr size_t TAIL_BYTES = 4096;                 // scratch for reading the end of a file
constexpr size_t REPORT_LINE_BYTES = 384;           // one anonymized line (256-byte log line + placeholders)
constexpr size_t REPORT_JOURNAL_BYTES = 12 * 1024;  // end of system.log copied into the report

const char* startWakeRoute = nullptr;

bool journalOn() { return SETTINGS.diagLogEnabled != 0; }

DiagnosticsLog::Config configFromSettings() {
  DiagnosticsLog::Config config;
  config.enabled = SETTINGS.diagLogEnabled != 0;
  config.anonymize = SETTINGS.diagAnonymize != 0;
  return config;
}

#if ORBITINK_BATTERY_DIAG_LOG
// Streams one power log through the summary, a line at a time (rows are ~110 bytes).
void summarizePowerFile(const char* path, PowerSummary& summary, char* chunk, size_t chunkBytes, char* line,
                        size_t lineBytes) {
  HalFile file = Storage.open(path, O_RDONLY);
  if (!file) return;
  size_t used = 0;
  bool overflow = false;
  int read;
  while ((read = file.read(chunk, chunkBytes)) > 0) {
    for (int i = 0; i < read; ++i) {
      const char c = chunk[i];
      if (c == '\n') {
        line[used] = '\0';
        if (!overflow) summary.addLine(line);
        used = 0;
        overflow = false;
      } else if (used + 1 < lineBytes) {
        line[used++] = c;
      } else {
        overflow = true;  // not a row this firmware wrote: skipped
      }
    }
  }
  file.close();
}

void summarizePower(Snapshot& out) {
  // 768 bytes for the walk only; the summary itself is a few counters.
  constexpr size_t CHUNK = 512, LINE = 256;
  auto buffer = makeUniqueNoThrow<char[]>(CHUNK + LINE);
  if (!buffer) {
    LOG_ERR("DIAG", "No memory to read the power journal");
    return;
  }
  PowerSummary summary;
  // The rotated file first: its last row and the current file's first row are one interval.
  summarizePowerFile(POWER_PATH_1, summary, buffer.get(), CHUNK, buffer.get() + CHUNK, LINE);
  summarizePowerFile(POWER_PATH, summary, buffer.get(), CHUNK, buffer.get() + CHUNK, LINE);
  out.awakeTenthsPerHour = summary.awakeTenthsPerHour();
  out.sleepTenthsPerDay = summary.sleepTenthsPerDay();
  out.awakeSeconds = summary.awakeSeconds();
  out.sleepMinutes = summary.sleepMinutes();
  out.wakes = summary.wakes();
}
#endif

void recordPower(BatteryDiagnosticLog::Event event, const char* route) {
#if ORBITINK_BATTERY_DIAG_LOG
  if (!journalOn() || !Storage.ready()) return;
  if (!Storage.ensureDirectoryExists(DiagnosticsLog::DIRECTORY)) return;
  {
    HalFile file = Storage.open(POWER_PATH, O_RDONLY);
    const size_t size = file ? file.size() : 0;
    file.close();
    if (size >= POWER_ROTATE_BYTES) {
      if (Storage.exists(POWER_PATH_1)) Storage.remove(POWER_PATH_1);
      if (!Storage.rename(POWER_PATH, POWER_PATH_1)) LOG_ERR("DIAG", "Cannot rotate power journal");
    }
  }
  BatteryDiagnosticLog::record(event, BoardConfig::ACTIVE.name, route);
#else
  (void)event;
  (void)route;
#endif
}

#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
// Read-only view of the SDK's VCOM records through HalDisplay::vcomRecord(), which follows
// the SDK's crash-safe history (freeink-sdk f588436). Older SDK pins kept one reading
// ("vcom_dc", 0 = failed measurement), still shown while no history exists.
void readEegoVcom(Vcom& out) {
  const HalDisplay::VcomRecord record = display.vcomRecord();
  out.attempts = record.attempts;
  out.readings = record.readings;
  out.value = record.readings == 3 ? record.inUse : record.newest;
  out.state = record.readings == 3  ? VcomState::Calibrated
              : record.readings > 0 ? VcomState::Partial
                                    : VcomState::NotMeasured;
  if (record.readings) return;
  nvs_handle_t handle;
  uint8_t single = 0;
  if (nvs_open("freeink_epd", NVS_READONLY, &handle) != ESP_OK) return;
  if (nvs_get_u8(handle, "vcom_dc", &single) == ESP_OK) {
    out.readings = single ? 1 : 0;
    out.value = single;
    out.state = single ? VcomState::Calibrated : VcomState::Failed;
  }
  nvs_close(handle);
}
#endif

void readVcom(Vcom& out) {
#if defined(SIMULATOR)
  out.state = VcomState::Simulated;
#elif FREEINK_DEVICE_EEGO_A4
  readEegoVcom(out);
#elif ORBITINK_DEVICE_METALIO_EINK4PLUS
  // The panel runs at the maker's value: SDK patch 0017.
  out.state = VcomState::MakerValue;
#else
  out.state = VcomState::NotApplicable;
#endif
}

// Copies the last line of `path` (at most `capacity - 1` bytes, anonymized) into `out`.
void lastLineOf(const char* path, char* out, size_t capacity) {
  out[0] = '\0';
  HalFile file = Storage.open(path, O_RDONLY);
  if (!file) return;
  char tail[192];
  const size_t size = file.size();
  const size_t take = size < sizeof(tail) - 1 ? size : sizeof(tail) - 1;
  if (take == 0 || !file.seekSet(size - take) || file.read(tail, take) != static_cast<int>(take)) {
    file.close();
    return;
  }
  file.close();
  size_t end = take;
  while (end > 0 && (tail[end - 1] == '\n' || tail[end - 1] == '\r')) --end;
  size_t start = end;
  while (start > 0 && tail[start - 1] != '\n') --start;
  if (end <= start) return;
  char sanitized[192];
  const size_t length = diag::sanitizeLine(nullptr, 0, tail + start, end - start, sanitized, sizeof(sanitized));
  snprintf(out, capacity, "%.*s", static_cast<int>(length), sanitized);
}

uint32_t fnv1a(uint32_t hash, const uint8_t* data, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    hash ^= data[i];
    hash *= 16777619u;
  }
  return hash;
}

// --- Report writing ---------------------------------------------------------

class ReportWriter {
 public:
  // `lineScratch` holds REPORT_LINE_BYTES: anonymized lines are built there, off the stack.
  ReportWriter(HalFile& file, char* lineScratch) : file_(file), out_(lineScratch) {}
  bool ok() const { return ok_; }
  void line(const char* format, ...) __attribute__((format(printf, 2, 3))) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(buffer, sizeof(buffer) - 1, format, args);
    va_end(args);
    if (length < 0) return;
    size_t size = static_cast<size_t>(length) < sizeof(buffer) - 1 ? static_cast<size_t>(length) : sizeof(buffer) - 2;
    buffer[size++] = '\n';
    write(buffer, size);
  }
  void write(const char* data, size_t length) {
    if (ok_ && file_.write(data, length) != length) ok_ = false;
  }
  // Writes `text` line by line, anonymized.
  void sanitized(const char* text, size_t length) {
    char* out = out_;
    size_t start = 0;
    while (start < length) {
      const char* nl = static_cast<const char*>(memchr(text + start, '\n', length - start));
      const size_t lineLength = nl ? static_cast<size_t>(nl - (text + start)) + 1 : length - start;
      diag::ParsedLine parsed;
      // Journal lines start with their category code; the logger shape follows it.
      const char* body = text + start;
      size_t bodyLength = lineLength;
      if (bodyLength > 5 && body[4] == ' ' && body[5] == '[') {
        body += 5;
        bodyLength -= 5;
      }
      const bool structured = diag::parseLine(body, bodyLength, parsed);
      const size_t outLength =
          diag::sanitizeLine(structured ? parsed.origin : nullptr, structured ? parsed.originLength : 0, text + start,
                             lineLength, out, REPORT_LINE_BYTES);
      write(out, outLength);
      start += lineLength;
    }
    if (length > 0 && text[length - 1] != '\n') write("\n", 1);
  }
  // Copies the last `maxBytes` of `path` (whole lines), anonymized.
  void tail(const char* path, size_t maxBytes, char* scratch, size_t scratchBytes) {
    HalFile source = Storage.open(path, O_RDONLY);
    if (!source) {
      line("(absent)");
      return;
    }
    const size_t size = source.size();
    size_t offset = size > maxBytes ? size - maxBytes : 0;
    bool skipPartial = offset > 0;
    if (!source.seekSet(offset)) {
      source.close();
      line("(unreadable)");
      return;
    }
    size_t carry = 0;
    while (ok_) {
      const int read = source.read(scratch + carry, scratchBytes - carry);
      if (read <= 0) break;
      size_t available = carry + static_cast<size_t>(read);
      size_t begin = 0;
      if (skipPartial) {
        const char* nl = static_cast<const char*>(memchr(scratch, '\n', available));
        if (!nl) {
          carry = 0;
          continue;
        }
        begin = static_cast<size_t>(nl - scratch) + 1;
        skipPartial = false;
      }
      size_t lastNewline = available;
      while (lastNewline > begin && scratch[lastNewline - 1] != '\n') --lastNewline;
      if (lastNewline == begin) lastNewline = available;  // a line longer than the scratch
      sanitized(scratch + begin, lastNewline - begin);
      carry = available - lastNewline;
      memmove(scratch, scratch + lastNewline, carry);
    }
    if (carry > 0) sanitized(scratch, carry);
    source.close();
  }

 private:
  HalFile& file_;
  char* out_;
  bool ok_ = true;
};

const char* vcomStateName(VcomState state) {
  switch (state) {
    case VcomState::NotApplicable:
      return "not applicable";
    case VcomState::Simulated:
      return "simulated";
    case VcomState::NotMeasured:
      return "not measured";
    case VcomState::Failed:
      return "measurement failed, stock value in use";
    case VcomState::Partial:
      return "partially measured";
    case VcomState::Calibrated:
      return "measured";
    case VcomState::MakerValue:
      return "maker's value, not measured";
  }
  return "unknown";
}

}  // namespace

void describeVcom(const Vcom& vcom, char* out, const size_t capacity) {
  switch (vcom.state) {
    case VcomState::Partial:
    case VcomState::Calibrated:
      snprintf(out, capacity, "%s, 0x%02X (%u/3 readings, %u attempts)", vcomStateName(vcom.state), vcom.value,
               vcom.readings, vcom.attempts);
      return;
    default:
      snprintf(out, capacity, "%s", vcomStateName(vcom.state));
      return;
  }
}

void applySettings() {
  DiagnosticsLog::apply(configFromSettings());
  Trace::applySettings();
}

void settingChanged(uint8_t CrossPointSettings::* field) {
  if (field == &CrossPointSettings::diagLogEnabled || field == &CrossPointSettings::diagAnonymize ||
      field == &CrossPointSettings::diagTrace || field == &CrossPointSettings::diagTraceMinutes) {
    applySettings();
  }
}

void recordStart(const char* wakeRoute) {
  startWakeRoute = wakeRoute;
  const auto info = HalDeviceInfo::capture();
  LOG_INF("DIAG", "Start %s (%s, tree %s, %s) on %s, reset=%s, wake=%s", AppVersion::version(), AppVersion::gitSha(),
          AppVersion::sourceTree(), AppVersion::buildEnvironment(), ORBITINK_FIRMWARE_DEVICE_TYPE,
          resetReasonName(info.resetReason), wakeRoute ? wakeRoute : "?");
  recordPower(BatteryDiagnosticLog::Event::Wake, wakeRoute);
}

void recordRestartMemory() {
#if !defined(SIMULATOR)
  const auto internal = byteHeapSnapshot(MemoryPool::Internal);
  const auto psram = byteHeapSnapshot(MemoryPool::Psram);
  // Read by scripts/reader_metrics.py: keep the format.
  LOG_INF("DIAG", "Restart memory: internal %lu/%lu, low %lu, psram %lu/%lu", static_cast<unsigned long>(internal.free),
          static_cast<unsigned long>(internal.largest),
          static_cast<unsigned long>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          static_cast<unsigned long>(psram.free), static_cast<unsigned long>(psram.largest));
#endif
}

void recordCardWrites() {
  char writes[192];
  if (metrics::card::describe(writes, sizeof(writes))) LOG_INF("DIAG", "SD writes: %s", writes);
}

void recordSleep() {
  LOG_INF("DIAG", "Sleep after %lu s", static_cast<unsigned long>(millis() / 1000));
  recordCardWrites();
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  char touchLine[112];
  eegoA4TouchLine().describe(touchLine, sizeof(touchLine));
  LOG_INF("DIAG", "Touch line GPIO9: %s", touchLine);
#endif
  recordPower(BatteryDiagnosticLog::Event::Sleep, nullptr);
  Trace::beforeSleep();
  DiagnosticsLog::flush();
}

void service() {
  DiagnosticsLog::service();
  Trace::service();
}

const char* resetReasonName(const uint8_t reason) {
  static constexpr const char* NAMES[] = {"UNKNOWN",  "POWERON", "EXT",        "SW",        "PANIC", "INT_WDT",
                                          "TASK_WDT", "WDT",     "DEEPSLEEP",  "BROWNOUT",  "SDIO",  "USB",
                                          "JTAG",     "EFUSE",   "PWR_GLITCH", "CPU_LOCKUP"};
  return reason < sizeof(NAMES) / sizeof(NAMES[0]) ? NAMES[reason] : "OTHER";
}

void capture(Snapshot& out) {
  out.hardware = HalDeviceInfo::capture();
  out.resetReason = out.hardware.resetReason;
  out.wakeRoute = startWakeRoute;
#if !defined(SIMULATOR)
  if (const esp_partition_t* running = esp_ota_get_running_partition()) {
    out.runningSlot = running->label;
    out.appPartitionBytes = running->size;
  }
  out.appBytes = ESP.getSketchSize();
#endif
  if (out.hardware.sdReady && CardSpace::isQuickToCount()) {
    out.sdUsedBytes = Storage.usedBytes();
    out.sdUsedKnown = true;
  }
  readVcom(out.vcom);
#if ORBITINK_BATTERY_DIAG_LOG
  HalPowerManager::BatteryDiagnostics battery;
  if (powerManager.getBatteryDiagnostics(battery)) {
    out.batteryKnown = battery.socKnown;
    out.batteryPercent = battery.soc;
    out.batteryMillivolts = battery.millivoltsKnown ? battery.millivolts : 0;
    out.chargingKnown = battery.chargingKnown;
    out.charging = battery.charging;
  }
#else
  // A silent gauge (SDK-1-b) is unknown, not 0 % (DIAG-b).
  out.batteryKnown = powerManager.batteryPercentageKnown();
  out.batteryPercent = out.batteryKnown ? powerManager.getBatteryPercentage() : 0;
#endif
  out.bookOrbitConfigured = BOOKORBIT_STORE.hasCredentials();
  if (out.hardware.sdReady) {
    BookOrbitServerInfo::load(out.server);
    lastLineOf(SyncLog::PATH, out.lastSync, sizeof(out.lastSync));
    lastLineOf(BENCH_PATH, out.lastBench, sizeof(out.lastBench));
#if ORBITINK_BATTERY_DIAG_LOG
    summarizePower(out);
#endif
  }
  out.journal = DiagnosticsLog::status();
}

BenchResult runBenchmarks(GfxRenderer& renderer) {
  BenchResult result;
  constexpr size_t CHUNK = 4096;
  constexpr size_t SD_BYTES = 256 * 1024;
  constexpr char TEMP_PATH[] = ORBITINK_DATA_DIR "/diagnostics/bench.tmp";
  // Only during the run: 4 KB for SD and CPU work (internal RAM, the SD transfer buffer).
  auto buffer = makeHeapByteBufferNoThrow(CHUNK);
  if (!buffer || !Storage.ready() || !Storage.ensureDirectoryExists(DiagnosticsLog::DIRECTORY)) {
    LOG_ERR("BENCH", "Benchmarks need 4 KB of RAM and the SD card");
    return result;
  }
  // Full CPU speed for every run, so results compare across runs.
  HalPowerManager::Lock cpuLock;
  DiagnosticsLog::flush();

  for (size_t i = 0; i < CHUNK; ++i) buffer[i] = static_cast<uint8_t>(i * 31u + 7u);
  uint32_t expected = 2166136261u;
  {
    HalFile file = Storage.open(TEMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
    if (!file) {
      LOG_ERR("BENCH", "Cannot create the SD test file");
      return result;
    }
    const unsigned long start = micros();
    bool ok = true;
    for (size_t written = 0; written < SD_BYTES && ok; written += CHUNK) {
      buffer[0] = static_cast<uint8_t>(written / CHUNK);
      expected = fnv1a(expected, buffer.get(), CHUNK);
      ok = file.write(buffer.get(), CHUNK) == CHUNK;
    }
    file.flush();
    ok = file.close() && ok;
    const unsigned long elapsed = micros() - start;
    if (!ok) {
      LOG_ERR("BENCH", "SD test file write failed");
      Storage.remove(TEMP_PATH);
      return result;
    }
    result.sdWriteKBps = elapsed ? static_cast<uint32_t>((SD_BYTES / 1024) * 1000000ull / elapsed) : 0;
  }
  {
    HalFile file = Storage.open(TEMP_PATH, O_RDONLY);
    uint32_t hash = 2166136261u;
    const unsigned long start = micros();
    size_t total = 0;
    int read;
    while (file && (read = file.read(buffer.get(), CHUNK)) > 0) {
      hash = fnv1a(hash, buffer.get(), static_cast<size_t>(read));
      total += static_cast<size_t>(read);
    }
    const unsigned long elapsed = micros() - start;
    file.close();
    result.sdVerified = total == SD_BYTES && hash == expected;
    result.sdReadKBps = elapsed ? static_cast<uint32_t>((total / 1024) * 1000000ull / elapsed) : 0;
  }
  Storage.remove(TEMP_PATH);

  {
    uint32_t hash = 2166136261u;
    const unsigned long start = millis();
    for (int pass = 0; pass < 1024; ++pass) hash = fnv1a(hash, buffer.get(), CHUNK);
    // Stored before the clock is read: releases drop LOG_DBG, and the loop went with it (0 ms).
    [[maybe_unused]] volatile uint32_t kept = hash;
    result.cpuMs = static_cast<uint32_t>(millis() - start);
  }

  if (psramHeapAvailable()) {
    constexpr size_t PSRAM_BYTES = 64 * 1024;
    auto source = makePsramByteBufferNoThrow(PSRAM_BYTES);
    auto target = makePsramByteBufferNoThrow(PSRAM_BYTES);
    if (source && target) {
      memset(source.get(), 0x5a, PSRAM_BYTES);
      const unsigned long start = micros();
      for (int pass = 0; pass < 32; ++pass) memcpy(target.get(), source.get(), PSRAM_BYTES);
      const unsigned long elapsed = micros() - start;
      result.psramCopyMBps = elapsed ? static_cast<uint32_t>((32ull * PSRAM_BYTES) / elapsed) : 0;  // bytes/us = MB/s
    }
  }

  // Display: a checkerboard band pattern, full refresh then fast refresh.
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  renderer.clearScreen();
  for (int y = 0; y < height; y += 48) {
    for (int x = ((y / 48) % 2) * 48; x < width; x += 96) renderer.fillRect(x, y, 48, 48, true);
  }
  unsigned long start = millis();
  renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  result.displayFullMs = static_cast<uint32_t>(millis() - start);
  renderer.clearScreen();
  for (int y = 0; y < height; y += 48) {
    for (int x = (((y / 48) + 1) % 2) * 48; x < width; x += 96) renderer.fillRect(x, y, 48, 48, true);
  }
  start = millis();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  result.displayFastMs = static_cast<uint32_t>(millis() - start);

  const auto info = HalDeviceInfo::capture();
  result.heapFree = info.internalFree;
  result.heapLargest = info.internalLargest;
  result.ok = result.sdVerified;

  LOG_INF("BENCH", "sd_w=%lu KB/s sd_r=%lu KB/s ok=%d cpu=%lu ms psram=%lu MB/s full=%lu ms fast=%lu ms",
          static_cast<unsigned long>(result.sdWriteKBps), static_cast<unsigned long>(result.sdReadKBps),
          result.sdVerified ? 1 : 0, static_cast<unsigned long>(result.cpuMs),
          static_cast<unsigned long>(result.psramCopyMBps), static_cast<unsigned long>(result.displayFullMs),
          static_cast<unsigned long>(result.displayFastMs));

  const bool exists = Storage.exists(BENCH_PATH);
  HalFile csv = Storage.open(BENCH_PATH, O_WRONLY | O_CREAT | O_APPEND);
  if (csv) {
    char row[256];
    if (!exists) {
      const char header[] =
          "utc,version,git_sha,device,sd_write_kbps,sd_read_kbps,sd_verified,cpu_fnv_4mb_ms,psram_copy_mbps,"
          "display_full_ms,display_fast_ms,heap_free,heap_largest\n";
      csv.write(header, sizeof(header) - 1);
    }
    const int length =
        snprintf(row, sizeof(row), "%lld,%s,%s,%s,%lu,%lu,%d,%lu,%lu,%lu,%lu,%lu,%lu\n",
                 static_cast<long long>(time(nullptr)), AppVersion::version(), AppVersion::gitSha(),
                 ORBITINK_FIRMWARE_DEVICE_TYPE, static_cast<unsigned long>(result.sdWriteKBps),
                 static_cast<unsigned long>(result.sdReadKBps), result.sdVerified ? 1 : 0,
                 static_cast<unsigned long>(result.cpuMs), static_cast<unsigned long>(result.psramCopyMBps),
                 static_cast<unsigned long>(result.displayFullMs), static_cast<unsigned long>(result.displayFastMs),
                 static_cast<unsigned long>(result.heapFree), static_cast<unsigned long>(result.heapLargest));
    if (length > 0 && static_cast<size_t>(length) < sizeof(row)) csv.write(row, static_cast<size_t>(length));
    csv.close();
  } else {
    LOG_ERR("BENCH", "Cannot append to bench.csv");
  }
  return result;
}

bool parseBenchRow(const char* row, BenchResult& out) {
  // utc,version,git_sha,device, then nine numbers.
  const char* p = row;
  for (int skip = 0; skip < 4; ++skip) {
    p = strchr(p, ',');
    if (!p) return false;
    ++p;
  }
  unsigned long values[9];
  for (unsigned long& value : values) {
    char* end = nullptr;
    value = strtoul(p, &end, 10);
    if (end == p) return false;
    p = (*end == ',') ? end + 1 : end;
  }
  out.sdWriteKBps = values[0];
  out.sdReadKBps = values[1];
  out.sdVerified = values[2] != 0;
  out.cpuMs = values[3];
  out.psramCopyMBps = values[4];
  out.displayFullMs = values[5];
  out.displayFastMs = values[6];
  out.heapFree = values[7];
  out.heapLargest = values[8];
  out.ok = out.sdVerified;
  return true;
}

ExportResult exportReport() {
  if (!Storage.ready() || !Storage.ensureDirectoryExists(DiagnosticsLog::DIRECTORY)) {
    LOG_ERR("DIAG", "Report: SD unavailable");
    return ExportResult::StorageUnavailable;
  }
  DiagnosticsLog::flush();
  // 4.4 KB scratch for copying file tails and building anonymized lines, only while
  // exporting; the snapshot is ~600 B and stays off the main-task stack.
  auto scratch = makeHeapByteBufferNoThrow(TAIL_BYTES + REPORT_LINE_BYTES);
  auto snapshot = makeUniqueNoThrow<Snapshot>();
  if (!scratch || !snapshot) {
    LOG_ERR("DIAG", "Report: out of memory");
    return ExportResult::OutOfMemory;
  }
  capture(*snapshot);
  const Snapshot& s = *snapshot;
  char* tailBuffer = reinterpret_cast<char*>(scratch.get());

  HalFile file = Storage.open(REPORT_TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file) {
    LOG_ERR("DIAG", "Report: cannot create the file");
    return ExportResult::WriteFailed;
  }
  ReportWriter w(file, tailBuffer + TAIL_BYTES);
  w.line("OrbitInk diagnostic report (anonymized)");
  w.line("generated_utc=%lld uptime_s=%lu", static_cast<long long>(time(nullptr)),
         static_cast<unsigned long>(s.hardware.uptimeSeconds));
  w.line("");
  w.line("[firmware]");
  w.line("version=%s git=%s dirty=%s tree=%s env=%s sdk=%s target=%s", AppVersion::version(), AppVersion::gitSha(),
         AppVersion::gitDirtyFlag(), AppVersion::sourceTree(), AppVersion::buildEnvironment(), AppVersion::sdkSha(),
         ORBITINK_FIRMWARE_DEVICE_TYPE);
  w.line("running_slot=%s image_bytes=%lu slot_bytes=%lu", s.runningSlot ? s.runningSlot : "-",
         static_cast<unsigned long>(s.appBytes), static_cast<unsigned long>(s.appPartitionBytes));
  w.line("");
  w.line("[hardware]");
  const auto& h = s.hardware;
  w.line("device=%s chip=%s rev=%u cores=%u cpu_mhz=%u flash_bytes=%lu", h.device ? h.device : "-",
         h.chip ? h.chip : "-", h.chipRevision, h.cores, h.cpuMHz, static_cast<unsigned long>(h.flashBytes));
  w.line("display=%s/%s %ux%u touch=%s", h.displayController ? h.displayController : "-",
         h.displayPanel ? h.displayPanel : "-", h.width, h.height, h.touchController ? h.touchController : "-");
#ifndef SIMULATOR
  const HalDisplay::Health panel = display.health();
  w.line("display_ready=%d display_failures=%lu display_last_error=%d", panel.ready ? 1 : 0,
         static_cast<unsigned long>(panel.totalFailed), panel.lastError);
#endif
  w.line("reset=%s wake=%s", resetReasonName(s.resetReason), s.wakeRoute ? s.wakeRoute : "-");
  w.line("");
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  // GPIO9 against the contacts read by polling, since the last start (lib/hal/TouchLineWatch.h).
  char touchLine[112];
  eegoA4TouchLine().describe(touchLine, sizeof(touchLine));
  w.line("[touch_line_gpio9]");
  w.line("%s", touchLine);
  w.line("");
#endif
  w.line("[memory]");
  w.line("internal_free=%lu internal_min=%lu internal_largest=%lu", static_cast<unsigned long>(h.internalFree),
         static_cast<unsigned long>(h.internalMinimum), static_cast<unsigned long>(h.internalLargest));
  w.line("psram_total=%lu psram_free=%lu psram_largest=%lu", static_cast<unsigned long>(h.psramTotal),
         static_cast<unsigned long>(h.psramFree), static_cast<unsigned long>(h.psramLargest));
  w.line("");
  // Counters since power-on (lib/Diagnostics/DiagnosticsMetrics). Open files are counted by
  // the device HAL only: always 0 on the simulator.
  w.line("[metrics]");
  w.line("alloc_failures=%lu largest_refused_bytes=%lu largest_refused_caps=0x%lx memory_fallbacks=%lu",
         static_cast<unsigned long>(metrics::value(metrics::Counter::AllocFailures)),
         static_cast<unsigned long>(metrics::largestAllocFailure()),
         static_cast<unsigned long>(metrics::largestAllocFailureCaps()),
         static_cast<unsigned long>(metrics::value(metrics::Counter::MemoryFallbacks)));
  w.line("files_open=%lu files_open_peak=%lu files_opened=%lu simulated=%d",
         static_cast<unsigned long>(metrics::filesOpen()), static_cast<unsigned long>(metrics::filesOpenPeak()),
         static_cast<unsigned long>(metrics::value(metrics::Counter::FilesOpened)), h.simulated ? 1 : 0);
  w.line("lookahead_used=%lu lookahead_discarded=%lu silent_restarts=%lu",
         static_cast<unsigned long>(metrics::value(metrics::Counter::LookaheadUsed)),
         static_cast<unsigned long>(metrics::value(metrics::Counter::LookaheadDiscarded)),
         static_cast<unsigned long>(metrics::value(metrics::Counter::SilentRestarts)));
  w.line("bookorbit_events_held=%lu bookorbit_events_lost=%lu",
         static_cast<unsigned long>(BookOrbitStatsQueue::deferredCount()),
         static_cast<unsigned long>(BookOrbitStatsQueue::lostEventCount()));
  w.line("");
  // files/bytes/calls/syncs asked by the firmware since the last start, by family of files.
  char writes[192];
  w.line("[storage_writes]");
  w.line("%s", metrics::card::describe(writes, sizeof(writes)) ? writes : "none");
  w.line("");
  w.line("[storage]");
  w.line("sd_ready=%d transport=%s total_bytes=%llu used_bytes=%s", h.sdReady ? 1 : 0, h.sdmmc ? "SDMMC" : "SPI",
         static_cast<unsigned long long>(h.sdBytes), s.sdUsedKnown ? "known" : "not counted (FAT32)");
  if (s.sdUsedKnown) w.line("used=%llu", static_cast<unsigned long long>(s.sdUsedBytes));
  w.line("");
  w.line("[display_vcom]");
  w.line("state=%s readings=%u attempts=%u value=0x%02X", vcomStateName(s.vcom.state), s.vcom.readings, s.vcom.attempts,
         s.vcom.value);
  w.line("");
  w.line("[battery]");
  w.line("known=%d percent=%u millivolts=%u charging=%s", s.batteryKnown ? 1 : 0, s.batteryPercent, s.batteryMillivolts,
         s.chargingKnown ? (s.charging ? "yes" : "no") : "unknown");
  w.line("awake_seconds=%lu awake_tenths_per_hour=%d sleep_minutes=%lu sleep_tenths_per_day=%d wakes=%u",
         static_cast<unsigned long>(s.awakeSeconds), s.awakeTenthsPerHour, static_cast<unsigned long>(s.sleepMinutes),
         s.sleepTenthsPerDay, s.wakes);
  w.line("");
  w.line("[bookorbit_sync]");
  w.line("account_configured=%d", s.bookOrbitConfigured ? 1 : 0);
  {
    static constexpr const char* VERDICTS[] = {"not_checked", "no_version_route", "partial", "compatible"};
    const auto& server = s.server;
    w.line("server=%s version=\"%s\" capabilities=%u sidecar_state=%d checked_utc=%lld",
           VERDICTS[static_cast<uint8_t>(BookOrbitServerInfo::verdict(server))], server.version,
           static_cast<unsigned>(server.capabilityCount), server.sidecarState ? 1 : 0,
           static_cast<long long>(server.checkedUtc));
  }
  w.line("-- last requests (%s)", SyncLog::PATH);
  w.tail(SyncLog::PATH, 2048, tailBuffer, TAIL_BYTES);
  w.line("");
  w.line("[journal]");
  const auto& j = s.journal;
  w.line(
      "enabled=%d size_kb=%lu anonymize=%d buffer=%lu psram=%d pending=%lu dropped=%lu flushes=%lu "
      "failed=%lu written=%llu",
      j.active ? 1 : 0, static_cast<unsigned long>(DiagnosticsLog::TOTAL_BYTES / 1024), SETTINGS.diagAnonymize ? 1 : 0,
      static_cast<unsigned long>(j.bufferBytes), j.psramBuffer ? 1 : 0, static_cast<unsigned long>(j.pendingBytes),
      static_cast<unsigned long>(j.droppedLines), static_cast<unsigned long>(j.flushes),
      static_cast<unsigned long>(j.failedFlushes), static_cast<unsigned long long>(j.writtenBytes));
  for (size_t c = 0; c < static_cast<size_t>(diag::Category::Count); ++c) {
    if (j.errorsByCategory[c]) {
      w.line("errors_%s=%lu", diag::categoryCode(static_cast<diag::Category>(c)),
             static_cast<unsigned long>(j.errorsByCategory[c]));
    }
  }
  w.line("");
  w.line("[starts_and_sleeps] (%s)", POWER_PATH);
  w.tail(POWER_PATH, 3072, tailBuffer, TAIL_BYTES);
  w.line("");
  w.line("[benchmarks] (%s)", BENCH_PATH);
  w.tail(BENCH_PATH, 2048, tailBuffer, TAIL_BYTES);
  w.line("");
  w.line("[last_lines] (before the crash when this start follows one, else of this start)");
  {
    const std::string crash = getLastLogs();
    if (crash.empty()) {
      w.line("(none)");
    } else {
      w.sanitized(crash.data(), crash.size());
    }
  }
  w.line("");
  w.line("[journal_tail] (%s)", DiagnosticsLog::LOG_PATH);
  w.tail(DiagnosticsLog::LOG_PATH, REPORT_JOURNAL_BYTES, tailBuffer, TAIL_BYTES);

  const bool written = w.ok();
  const bool closed = file.close();
  if (!written || !closed) {
    LOG_ERR("DIAG", "Report: write failed");
    Storage.remove(REPORT_TMP_PATH);
    return ExportResult::WriteFailed;
  }
  if (Storage.exists(REPORT_PATH) && !Storage.remove(REPORT_PATH)) {
    LOG_ERR("DIAG", "Report: cannot replace the previous report");
    return ExportResult::WriteFailed;
  }
  if (!Storage.rename(REPORT_TMP_PATH, REPORT_PATH)) {
    LOG_ERR("DIAG", "Report: cannot publish the report");
    return ExportResult::WriteFailed;
  }
  LOG_INF("DIAG", "Report saved");
  return ExportResult::Saved;
}

ExportResult exportBundle() {
  const ExportResult report = exportReport();  // flushes the journal too
  if (report != ExportResult::Saved) return report;
  auto scratch = makeHeapByteBufferNoThrow(TAIL_BYTES + REPORT_LINE_BYTES);
  if (!scratch) {
    LOG_ERR("DIAG", "Bundle: out of memory");
    return ExportResult::OutOfMemory;
  }
  char* tailBuffer = reinterpret_cast<char*>(scratch.get());
  HalFile file = Storage.open(BUNDLE_TMP_PATH, O_WRONLY | O_CREAT | O_TRUNC);
  if (!file) {
    LOG_ERR("DIAG", "Bundle: cannot create the file");
    return ExportResult::WriteFailed;
  }
  ReportWriter w(file, tailBuffer + TAIL_BYTES);
  w.line("OrbitInk diagnostics (anonymized)");
  // Oldest journal first, so the lines read in the order they were written. Every line goes
  // through the anonymizer again, journal anonymization on or off.
  TraceLog::flush();
  for (const char* path :
       {REPORT_PATH, DiagnosticsLog::LOG_PATH_2, DiagnosticsLog::LOG_PATH_1, DiagnosticsLog::LOG_PATH, POWER_PATH_1,
        POWER_PATH, BENCH_PATH, TraceLog::PATH_1, TraceLog::PATH}) {
    w.line("");
    w.line("===== %s =====", path);
    w.tail(path, SIZE_MAX, tailBuffer, TAIL_BYTES);
  }
  const bool written = w.ok();
  const bool closed = file.close();
  if (!written || !closed) {
    LOG_ERR("DIAG", "Bundle: write failed");
    Storage.remove(BUNDLE_TMP_PATH);
    return ExportResult::WriteFailed;
  }
  if ((Storage.exists(BUNDLE_PATH) && !Storage.remove(BUNDLE_PATH)) || !Storage.rename(BUNDLE_TMP_PATH, BUNDLE_PATH)) {
    LOG_ERR("DIAG", "Bundle: cannot publish the file");
    return ExportResult::WriteFailed;
  }
  LOG_INF("DIAG", "Bundle saved");
  return ExportResult::Saved;
}

bool clearAll() {
  bool ok = DiagnosticsLog::clearFiles();
  if (!TraceLog::clearFiles()) ok = false;
  for (const char* path :
       {POWER_PATH, POWER_PATH_1, BENCH_PATH, REPORT_PATH, REPORT_TMP_PATH, BUNDLE_PATH, BUNDLE_TMP_PATH}) {
    if (Storage.exists(path) && !Storage.remove(path)) ok = false;
  }
  LOG_INF("DIAG", "Diagnostics files cleared");
  return ok;
}

}  // namespace Diagnostics
