#!/usr/bin/env python3
"""Exercise the production connection setup with a stopped-radio Wi-Fi fake."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "src/activities/network/WifiSelectionActivity.cpp").read_text()
start = source.index("void WifiSelectionActivity::attemptConnection()")
end = source.index("\n}", start) + 2
method = source[start:end]

harness = r'''
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

template <typename... Args> void log(const char*, Args...) {}
#define LOG_INF(...) log(__VA_ARGS__)
#define LOG_ERR(...) log(__VA_ARGS__)
#define LOG_DBG(...) log(__VA_ARGS__)

enum wl_status_t { WL_IDLE_STATUS, WL_DISCONNECTED };
enum class WifiSelectionState { CONNECTING, AUTO_CONNECTING, CONNECTION_FAILED };
constexpr int WIFI_STA = 1;
constexpr int ESP_MAC_WIFI_STA = 0, ESP_OK = 0, STR_ERROR_GENERAL_FAILURE = 1;
uint8_t sLastStaDisconnectReason = 2;
uint8_t sNoApFoundCount = 1;
bool sConnectionAttemptLoggingActive = true;
std::vector<std::string> calls;
bool macReadOk = true;

unsigned long millis() { return 1000; }
void delay(unsigned ms) { assert(ms == 100); calls.emplace_back("delay"); }
const char* tr(int) { return "General failure"; }
const char* wifiStatusName(wl_status_t) { return "DISCONNECTED"; }
struct { unsigned getFreeHeap() { return 90000; } unsigned getMaxAllocHeap() { return 49000; } } ESP;
struct {
  bool modeOk = true, resetOk = true, running = false;
  std::string hostname, ssid, password;
  void persistent(bool enabled) { assert(!enabled); calls.emplace_back("persistent"); }
  bool mode(int mode) {
    assert(mode == WIFI_STA);
    calls.emplace_back("station");
    running = modeOk;
    return modeOk;
  }
  bool disconnect(bool off, bool erase) {
    assert(off && erase);
    assert(!sConnectionAttemptLoggingActive);
    calls.emplace_back("reset");
    running = false;
    return resetOk;
  }
  void setHostname(const char* value) {
    assert(!running);
    hostname = value;
    calls.emplace_back("hostname");
  }
} WiFi;
namespace WifiChannelHint {
  wl_status_t begin(const std::string& name, const std::string& pass) {
    assert(sConnectionAttemptLoggingActive && sLastStaDisconnectReason == 0 && sNoApFoundCount == 0);
    WiFi.ssid = name;
    WiFi.password = pass;
    calls.emplace_back("begin");
    WiFi.running = true;
    return WL_DISCONNECTED;
  }
}

int esp_read_mac(uint8_t* mac, int type) {
  assert(type == ESP_MAC_WIFI_STA && !WiFi.running);
  calls.emplace_back("mac");
  for (unsigned i = 0; i < 6; ++i) mac[i] = 0xA0 + i;
  return macReadOk ? ESP_OK : -1;
}

// The production helper (RenderLock.h) without its lock: no render task here.
template <typename T> void setDrawn(T& field, std::type_identity_t<T> value) { std::swap(field, value); }

struct WifiSelectionActivity {
  bool autoConnecting = false, usedSavedPassword = false, selectedRequiresPassword = true;
  bool autoFailureHandled = false;
  unsigned long connectionStartTime = 0, lastConnectionStatusLogTime = 0;
  int lastLoggedWifiStatus = 0;
  WifiSelectionState state = WifiSelectionState::CONNECTION_FAILED;
  std::string selectedSSID = "test network", enteredPassword = " A!@#$%^&*() z ";
  std::string connectedIP = "old", connectionError = "old";
  void requestUpdate() {}
  void handleAutoConnectFailure() { autoFailureHandled = true; }
  void attemptConnection();
};
'''

cases = r'''
int main() {
  for (const bool automatic : {false, true}) {
    for (const bool encrypted : {false, true}) {
      calls.clear();
      WifiSelectionActivity activity;
      activity.autoConnecting = automatic;
      activity.selectedRequiresPassword = encrypted;
      activity.attemptConnection();
      assert((calls == std::vector<std::string>{"persistent", "station", "reset", "delay",
                                               "mac", "hostname", "begin"}));
      assert(WiFi.hostname == "OrbitInk-A0A1A2A3A4A5");
      assert(WiFi.ssid == activity.selectedSSID);
      assert(WiFi.password == (encrypted ? activity.enteredPassword : ""));
      assert(activity.connectedIP.empty() && activity.connectionError.empty());
      assert(activity.state == (automatic ? WifiSelectionState::AUTO_CONNECTING : WifiSelectionState::CONNECTING));
    }
  }

  // A mode failure must not start a connection or skip automatic fallback.
  WiFi.modeOk = false;
  for (const bool automatic : {false, true}) {
    calls.clear();
    WifiSelectionActivity activity;
    activity.autoConnecting = automatic;
    activity.attemptConnection();
    assert((calls == std::vector<std::string>{"persistent", "station"}));
    assert(activity.connectionError == "General failure");
    assert(!sConnectionAttemptLoggingActive);
    assert(activity.autoFailureHandled == automatic);
    if (!automatic) assert(activity.state == WifiSelectionState::CONNECTION_FAILED);
  }

  // Like upstream, reset failure still permits an explicit begin().
  WiFi.modeOk = true;
  WiFi.resetOk = false;
  calls.clear();
  WifiSelectionActivity resetFailure;
  resetFailure.attemptConnection();
  assert(calls.back() == "begin");

  // An unavailable hardware MAC must not prevent the connection.
  WiFi.resetOk = true;
  macReadOk = false;
  WiFi.hostname.clear();
  WifiSelectionActivity macFailure;
  macFailure.attemptConnection();
  assert(WiFi.hostname.empty() && WiFi.ssid == macFailure.selectedSSID);
}
'''

with tempfile.TemporaryDirectory(prefix="crossink-wifi-startup-") as tmp:
    root = Path(tmp)
    test_source = root / "test.cpp"
    test_source.write_text(harness + method + cases)
    executable = root / "test"
    subprocess.run([
        "c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=address,undefined", str(test_source), "-o", str(executable),
    ], check=True)
    subprocess.run([str(executable)], check=True)

# WIFI-1: two "AP not found" events stop only the quick attempt made before any scan (a
# scan then confirms whether the network is gone); a network the scan saw, a typed or
# hidden one, and a slow access point (fewer than 3 s) keep the full timeout.
policy_cases = r'''
#include <cassert>
#include "WifiNotFoundPolicy.h"
using WifiNotFoundPolicy::giveUpEarly;
static_assert(!giveUpEarly(2, 3000, false));  // the scan saw it, or typed / hidden: full timeout
static_assert(!giveUpEarly(1, 6900, true));   // a single "not found" is no proof
static_assert(!giveUpEarly(2, 2999, true));   // slow access point: wait at least 3 s
static_assert(!giveUpEarly(255, 100, true));
static_assert(giveUpEarly(2, 3000, true));
static_assert(giveUpEarly(5, 6000, true));
int main() {}
'''
give_up = source.index("WifiNotFoundPolicy::giveUpEarly(")
condition = source[give_up:source.index("{", give_up)]
assert "sNoApFoundCount" in condition and "now - connectionStartTime" in condition, condition
assert "autoConnecting && networks.empty()" in condition, condition
failure = source[source.index("void WifiSelectionActivity::handleAutoConnectFailure()"):]
failure = failure[:failure.index("\n}") + 2]
assert failure.index("if (!networks.empty())") < failure.index("startWifiScan(true);"), "no confirmation scan"
with tempfile.TemporaryDirectory(prefix="crossink-wifi-policy-") as tmp:
    test_source = Path(tmp) / "policy.cpp"
    test_source.write_text(policy_cases)
    subprocess.run([
        "c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
        "-I", str(ROOT / "src/activities/network"), str(test_source), "-o", str(Path(tmp) / "policy"),
    ], check=True)
    subprocess.run([str(Path(tmp) / "policy")], check=True)

# The channel hint, with the real source against a fake radio and NVS.
hint_stubs = {
    "Logging.h": "#pragma once\n#define LOG_INF(...) ((void)0)\n",
    "WiFi.h": r"""
#pragma once
#include <cassert>
#include <string>
enum wl_status_t { WL_DISCONNECTED };
enum { WIFI_FAST_SCAN, WIFI_ALL_CHANNEL_SCAN };
enum { WIFI_CONNECT_AP_BY_SIGNAL };
struct FakeWifi {
  int scanMethod = -1, beginChannel = -1, liveChannel = 6, liveRssi = -60;
  bool open = false;
  void setScanMethod(int method) { scanMethod = method; }
  void setSortMethod(int) {}
  wl_status_t begin(const char*, const char* pass = nullptr, int channel = 0) {
    open = pass == nullptr;
    beginChannel = channel;
    return WL_DISCONNECTED;
  }
  int channel() { return liveChannel; }
  int RSSI() { return liveRssi; }
};
inline FakeWifi WiFi;
""",
    "Preferences.h": r"""
#pragma once
#include <cstdint>
inline uint64_t stored = 0;
inline int writes = 0;
struct Preferences {
  bool begin(const char*, bool) { return true; }
  uint64_t getULong64(const char*, uint64_t) { return stored; }
  void putULong64(const char*, uint64_t value) { stored = value; ++writes; }
  void end() {}
};
""",
    "check.cpp": r"""
#include <Preferences.h>
#include "WifiChannelHint.h"
using namespace WifiChannelHint;
static_assert(unpack(pack({0xFFFFFFFFu, 14, -90})).network == 0xFFFFFFFFu);
static_assert(unpack(pack({1, 14, -90})).channel == 14 && unpack(pack({1, 14, -90})).rssi == -90);
static_assert(!usableFor(unpack(0), 0));
static_assert(!usableFor({7, 200, -50}, 7));
static bool searchesEverything(const char* ssid) {
  begin(ssid, "password");
  assert((WiFi.scanMethod == WIFI_ALL_CHANNEL_SCAN) == (WiFi.beginChannel == 0));
  return WiFi.scanMethod == WIFI_ALL_CHANNEL_SCAN;
}
int main() {
  // The first join searches every channel, and the next ones start where it answered.
  assert(searchesEverything("home"));
  joined("home");
  assert(!searchesEverything("home") && WiFi.beginChannel == 6);
  // A steady network costs no more NVS writes.
  joined("home");
  WiFi.liveRssi = -70;
  assert(!searchesEverything("home"));
  joined("home");
  assert(writes == 1);
  // Much weaker than when every channel was searched: the reader moved.
  WiFi.liveRssi = -71;
  assert(!searchesEverything("home"));
  joined("home");
  assert(searchesEverything("home"));
  joined("home");
  // The access point changed channel: the driver finds it, and the next join searches again.
  WiFi.liveChannel = 11;
  assert(!searchesEverything("home") && WiFi.beginChannel == 6);
  joined("home");
  assert(searchesEverything("home"));
  joined("home");
  assert(!searchesEverything("home") && WiFi.beginChannel == 11);
  // A failed join drops the hint.
  failed();
  assert(searchesEverything("home"));
  // A failed full search has no hint to drop.
  const int before = writes;
  failed();
  assert(writes == before);
  assert(searchesEverything("home"));
  joined("home");
  // A join stopped by the user calls neither and keeps it.
  assert(!searchesEverything("home"));
  assert(!searchesEverything("home"));
  // Another network never uses it, then takes its place; an open one has no password.
  assert(searchesEverything("hotspot"));
  begin("cafe", "");
  assert(WiFi.open && WiFi.scanMethod == WIFI_ALL_CHANNEL_SCAN);
  joined("cafe");
  begin("cafe", "");
  assert(WiFi.open && WiFi.scanMethod == WIFI_FAST_SCAN);
  assert(searchesEverything("home"));
}
""",
}
with tempfile.TemporaryDirectory(prefix="orbitink-wifi-hint-") as tmp:
    for name, content in hint_stubs.items():
        (Path(tmp) / name).write_text(content)
    subprocess.run([
        "c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
        "-I", tmp, "-I", str(ROOT / "src/network"), str(ROOT / "src/network/WifiChannelHint.cpp"),
        str(Path(tmp) / "check.cpp"), "-o", str(Path(tmp) / "hint"),
    ], check=True)
    subprocess.run([str(Path(tmp) / "hint")], check=True)

# Every way an attempt ends in checkConnectionStatus() tells the hint.
status = source[source.index("void WifiSelectionActivity::checkConnectionStatus()"):]
status = status[:status.index("\n}")]
assert status.count("WifiChannelHint::joined(") == 1 and status.count("WifiChannelHint::failed()") == 3

print("PASS: channel hint, upstream reset ordering, stopped-radio hostname, raw credentials, open/manual/auto and failure paths, early give-up only before the confirmation scan")
