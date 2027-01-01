#!/usr/bin/env python3
"""Run the production Wi-Fi scan requests and connection timeout against a fake radio.

This checks when a refused scan is asked for again and how long a join may take, in the
Wi-Fi screen and in the background connection. It does not check a real radio.
"""

from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "src/activities/network/WifiSelectionActivity.cpp").read_text()
header = (ROOT / "src/activities/network/WifiSelectionActivity.h").read_text()
background = (ROOT / "src/network/SavedWifiConnect.cpp").read_text()


def between(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


# The scan start, then processWifiScanResults() up to the reading of a finished scan.
scan_methods = between(source, "void WifiSelectionActivity::startWifiScan(", "  LOG_INF(\"WIFI\", \"WiFi scan complete")
scan_methods += "  ++resultsProcessed;\n}\n"
timeout_rule = between(source, "  const bool laterAutoAttempt", "  if (millis() - connectionStartTime")
constants = "\n".join(re.findall(r"^\s*static constexpr [\w ]+ (?:SCAN_|CONNECTION_TIMEOUT|AUTO_CONNECTION)\w* = .*;$",
                                 header, re.M))
background_constants = "\n".join(re.findall(r"^constexpr [\w ]+ (?:SCAN|POLL)_\w+ = .*;$", background, re.M))
background_scan = between(background, "bool startScan(", "// Saved networks the scan can see")

harness = r"""
#include <cassert>
#include <cstdint>
#include <string>
#include <vector>
#define LOG_DBG(...) ((void)0)
#define LOG_INF(...) ((void)0)
#define LOG_ERR(...) ((void)0)
enum { WIFI_SCAN_RUNNING = -1, WIFI_SCAN_FAILED = -2, WIFI_STA = 1 };
unsigned long now = 0;
unsigned long millis() { return now; }
void delay(unsigned long ms) { now += ms; }
struct FakeWiFi {
  int startsRefused = 0;  // scans the radio turns down before it accepts one
  bool stalls = false;    // the scan starts but never finishes
  int scanStarts = 0;
  bool running = false;
  unsigned long startedAt = 0;
  bool mode(int) { return true; }
  int getMode() const { return WIFI_STA; }
  int status() const { return 0; }
  void disconnect() {}
  int16_t scanNetworks(bool) {
    ++scanStarts;
    if (startsRefused > 0) {
      --startsRefused;
      return WIFI_SCAN_FAILED;
    }
    running = true;
    startedAt = now;
    return WIFI_SCAN_RUNNING;
  }
  // Like the Arduino core: a scan still running after its timeout reports a failure.
  int16_t scanComplete() const {
    if (!running) return WIFI_SCAN_FAILED;
    if (!stalls) return 2;
    return now - startedAt > 60000 ? WIFI_SCAN_FAILED : WIFI_SCAN_RUNNING;
  }
} WiFi;
enum class WifiSelectionState { SCANNING, NETWORK_LIST };
struct WifiSelectionActivity {
@CONSTANTS@
  uint8_t scanRetriesLeft = 0;
  void setNetworks(std::vector<int> found) { networks = std::move(found); }
  unsigned long scanRequestedAt = 0;
  WifiSelectionState state = WifiSelectionState::SCANNING;
  std::vector<int> networks, networkStatuses, networkRowItems;
  std::vector<std::string> autoAttemptedSsids;
  int topIndex = 0;
  bool autoConnecting = false;
  bool manualNetworkListRequested = false;
  int resultsProcessed = 0;
  void requestUpdate() {}
  void showWifiScanFailure() {
    autoConnecting = false;
    state = WifiSelectionState::NETWORK_LIST;
  }
  void startWifiScan(bool autoScan = false);
  void requestScan();
  void processWifiScanResults();
  unsigned long timeout() const {
@TIMEOUT@
    return timeoutMs;
  }
};
@METHODS@
namespace SavedWifiConnect { using StopCheck = bool (*)(); }
@BACKGROUND_CONSTANTS@
@BACKGROUND@

// Polls like the activity loop does until the scan is read or the list is shown.
WifiSelectionActivity poll(const int startsRefused) {
  WiFi = FakeWiFi{};
  WiFi.startsRefused = startsRefused;
  WifiSelectionActivity activity;
  activity.startWifiScan(true);
  for (int i = 0; i < 1000 && activity.state == WifiSelectionState::SCANNING && !activity.resultsProcessed; ++i) {
    activity.processWifiScanResults();
    now += 10;
  }
  return activity;
}

int main() {
  // A scan that starts at once is read with no second request.
  auto activity = poll(0);
  assert(activity.resultsProcessed == 1 && WiFi.scanStarts == 1);

  // A scan refused after a failed join is asked for again, and auto-connect goes on.
  for (int refused = 1; refused <= 3; ++refused) {
    activity = poll(refused);
    assert(activity.resultsProcessed == 1 && WiFi.scanStarts == refused + 1);
    assert(activity.autoConnecting && activity.state == WifiSelectionState::SCANNING);
  }

  // A radio that never scans still ends on the list, within three seconds.
  const unsigned long started = now;
  activity = poll(100);
  assert(activity.resultsProcessed == 0 && WiFi.scanStarts == 4);
  assert(activity.state == WifiSelectionState::NETWORK_LIST && now - started < 3000);

  // Asking for the list by hand while the scan is refused is not forgotten by the retry.
  WiFi = FakeWiFi{};
  WiFi.startsRefused = 1;
  WifiSelectionActivity manual;
  manual.startWifiScan(true);
  manual.autoConnecting = false;
  manual.manualNetworkListRequested = true;
  now += 600;
  manual.processWifiScanResults();
  assert(WiFi.scanStarts == 2 && manual.manualNetworkListRequested && !manual.autoConnecting);

  // A scan that ran and timed out is not started again.
  WiFi = FakeWiFi{};
  WiFi.stalls = true;
  WifiSelectionActivity timedOut;
  timedOut.startWifiScan(true);
  timedOut.processWifiScanResults();
  assert(timedOut.state == WifiSelectionState::SCANNING);
  now += 60001;
  timedOut.processWifiScanResults();
  assert(WiFi.scanStarts == 1 && timedOut.state == WifiSelectionState::NETWORK_LIST);

  // The first automatic join gets the time of a manual one; the next saved networks less.
  WifiSelectionActivity join;
  assert(join.timeout() == 15000);
  join.autoConnecting = true;
  join.autoAttemptedSsids = {"home"};
  assert(join.timeout() == 15000);
  join.autoAttemptedSsids = {"home", "backup"};
  assert(join.timeout() == 7000);

  // The background connection asks again the same number of times.
  const auto keepGoing = [] { return false; };
  for (int refused = 0; refused <= 3; ++refused) {
    WiFi = FakeWiFi{};
    WiFi.startsRefused = refused;
    assert(startScan(keepGoing) && WiFi.scanStarts == refused + 1);
  }
  WiFi = FakeWiFi{};
  WiFi.startsRefused = 100;
  const unsigned long backgroundStarted = now;
  assert(!startScan(keepGoing) && WiFi.scanStarts == 4 && now - backgroundStarted < 3000);

  // A key press or the end of the allowed time stops the retries at once.
  WiFi = FakeWiFi{};
  WiFi.startsRefused = 100;
  assert(!startScan([] { return true; }) && WiFi.scanStarts == 1);
}
"""
for name, value in (("@CONSTANTS@", constants), ("@TIMEOUT@", timeout_rule), ("@METHODS@", scan_methods),
                    ("@BACKGROUND_CONSTANTS@", background_constants), ("@BACKGROUND@", background_scan)):
    harness = harness.replace(name, value)
# The status name is only used by a log line.
harness = harness.replace("wifiStatusName(", "(")

with tempfile.TemporaryDirectory(prefix="orbitink-wifi-scan-") as tmp:
    test_source = Path(tmp) / "test.cpp"
    executable = Path(tmp) / "test"
    test_source.write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                    str(test_source), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)

print("PASS: refused Wi-Fi scans are asked again, in the screen and in the background; join timeouts")
