#pragma once

#include <BookOrbitServerInfo.h>
#include <DiagnosticsLog.h>
#include <HalDeviceInfo.h>
#include <StoragePaths.h>

#include <cstddef>
#include <cstdint>

class GfxRenderer;
class CrossPointSettings;

// OrbitInk Diagnostics: the app side of lib/Diagnostics. Applies the persisted settings,
// keeps the start/sleep journal, gathers the status the Diagnostics screen and the web
// portal show, runs the benchmarks and writes the report. Main task only.
namespace Diagnostics {

inline constexpr const char* POWER_PATH = ORBITINK_DATA_DIR "/diagnostics/power.csv";
inline constexpr const char* POWER_PATH_1 = ORBITINK_DATA_DIR "/diagnostics/power.1.csv";
inline constexpr const char* BENCH_PATH = ORBITINK_DATA_DIR "/diagnostics/bench.csv";
inline constexpr const char* REPORT_PATH = ORBITINK_DATA_DIR "/diagnostics/report.txt";
inline constexpr const char* REPORT_TMP_PATH = ORBITINK_DATA_DIR "/diagnostics/report.txt.tmp";
// Everything in one file for the portal's "Download all diagnostics": a fresh report, the
// three journals oldest first, the power and benchmark logs. Always anonymized.
inline constexpr const char* BUNDLE_PATH = ORBITINK_DATA_DIR "/diagnostics/orbitink-diagnostics.txt";
inline constexpr const char* BUNDLE_TMP_PATH = ORBITINK_DATA_DIR "/diagnostics/orbitink-diagnostics.txt.tmp";

// Reads the diagnostics settings and turns the journal on or off accordingly.
void applySettings();
// Re-applies the settings when `field` is one of the diagnostics settings.
void settingChanged(uint8_t CrossPointSettings::* field);
// After SETTINGS are loaded at boot: writes the start line (reset reason, wake route,
// version) and, with the journal on, a start row in power.csv.
void recordStart(const char* wakeRoute);
// Before deep sleep, while the card is still mounted.
void recordSleep();
// Main loop.
void service();

enum class VcomState : uint8_t { NotApplicable, Simulated, NotMeasured, Failed, Partial, Calibrated, Fixed };
struct Vcom {
  VcomState state = VcomState::NotApplicable;
  uint8_t readings = 0;     // EEGO A4: valid readings recorded by the SDK (history of 3)
  uint8_t attempts = 0;     // EEGO A4: measurements OrbitInk ran (0 when not tracked)
  uint8_t value = 0;        // EEGO A4: VCOM_DC register value in use (0 when unknown)
  uint16_t millivolts = 0;  // Metalio: VCOM applied to the TPS65185
  bool fromBuild = false;   // Metalio: set by ORBITINK_METALIO_VCOM_MV rather than the maker default
};

struct Snapshot {
  HalDeviceInfo::Snapshot hardware;
  uint32_t appBytes = 0;           // running firmware image
  uint32_t appPartitionBytes = 0;  // its OTA slot
  const char* runningSlot = nullptr;
  uint64_t sdUsedBytes = 0;
  bool sdUsedKnown = false;
  Vcom vcom;
  bool batteryKnown = false;
  uint16_t batteryPercent = 0;
  uint16_t batteryMillivolts = 0;  // 0 when the board cannot read it
  bool charging = false;
  bool chargingKnown = false;
  bool bookOrbitConfigured = false;
  uint32_t booksWaiting = 0;  // books with unsent progress, highlights or statistics
  uint32_t parkedPositions = 0;
  BookOrbitServerInfo::Info server;  // last /plugin/version answer kept on the card
  char lastSync[96]{};               // last line of /.orbitink/sync.log, anonymized ("" when none)
  char lastBench[192]{};             // last row of bench.csv ("" when none)
  uint8_t resetReason = 0;
  const char* wakeRoute = nullptr;
  DiagnosticsLog::Status journal;
  // Battery use from power.csv (PowerSummary): tenths of a point per hour awake and per
  // day asleep, -1 when there is not enough yet.
  int awakeTenthsPerHour = -1;
  int sleepTenthsPerDay = -1;
  uint32_t awakeSeconds = 0;
  uint32_t sleepMinutes = 0;
  uint16_t wakes = 0;
};
// Reads the card (sync queues, logs): call from the main task, never while rendering.
void capture(Snapshot& out);
const char* resetReasonName(uint8_t reason);
// One-line English summary of the VCOM state (report, web portal).
void describeVcom(const Vcom& vcom, char* out, size_t capacity);

struct BenchResult {
  bool ok = false;
  uint32_t sdWriteKBps = 0;
  uint32_t sdReadKBps = 0;
  bool sdVerified = false;
  uint32_t cpuMs = 0;          // FNV-1a over 4 MB
  uint32_t psramCopyMBps = 0;  // 0 without PSRAM
  uint32_t displayFullMs = 0;
  uint32_t displayFastMs = 0;
  uint32_t heapFree = 0;
  uint32_t heapLargest = 0;
};
// Fixed workloads, same on every run and every version, appended to bench.csv. The
// display part paints a test pattern: the caller holds the render lock and repaints.
BenchResult runBenchmarks(GfxRenderer& renderer);

// Reads a bench.csv row back. False for the header or a malformed row.
bool parseBenchRow(const char* row, BenchResult& out);

enum class ExportResult : uint8_t { Saved, StorageUnavailable, OutOfMemory, WriteFailed };
// Writes REPORT_PATH (anonymized) through a temporary file.
ExportResult exportReport();
// Writes a new report, then BUNDLE_PATH (anonymized, whatever the journal setting says)
// through a temporary file.
ExportResult exportBundle();
// Deletes the journal, power, benchmark and report files.
bool clearAll();

}  // namespace Diagnostics
