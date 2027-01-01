"""Compile TrustedTime against host stubs and check its timezone contract."""

from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]

STUBS = {
    "Arduino.h": r'''
#pragma once
#include <cstdlib>
#include <ctime>
#include <cassert>
#include <sys/time.h>
inline int simulatedSetTime(const timeval*, const void*) { return 0; }
#define settimeofday simulatedSetTime
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) ((void)(lock))
#define portEXIT_CRITICAL(lock) ((void)(lock))
inline bool enabled = false;
inline bool completed = true;
inline int configurations = 0;
inline unsigned long ticks = 0;
inline bool coreLocked = false;
inline int dnsClears = 0;
#define pdMS_TO_TICKS(ms) (ms)
inline unsigned long millis() { return ticks; }
inline void delay(unsigned long ms) { ticks += ms; }
inline void configTzTime(const char* tz, const char*) {
  enabled = true;
  ++configurations;
  setenv("TZ", tz, 1);
  tzset();
}
''',
    "Preferences.h": r'''
#pragma once
#include <cstdint>
#include <cstring>
// Stands in for NVS: keeps the last written values for the process so init()'s
// restore and adopt()'s wear guard are observable.
inline int64_t storedFloor = 0;
inline int64_t storedChipSync = 0;
inline int64_t& stored(const char* key) { return strcmp(key, "floor") == 0 ? storedFloor : storedChipSync; }
struct Preferences {
  bool begin(const char*, bool) { return true; }
  int64_t getLong64(const char* key, int64_t value) { return value ? value : stored(key); }
  void putLong64(const char* key, int64_t v) { stored(key) = v; }
  void end() {}
};
''',
    "Logging.h": '#pragma once\n#define LOG_DBG(...) ((void)0)\n#define LOG_ERR(...) ((void)0)\n#define LOG_INF(...) ((void)0)\n',
    "esp_netif.h": r'''
#pragma once
#include <Arduino.h>
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
inline const char* esp_err_to_name(esp_err_t) { return "test"; }
inline esp_err_t esp_netif_tcpip_exec(esp_err_t (*fn)(void*), void* arg) {
  coreLocked = true;
  auto result = fn(arg);
  coreLocked = false;
  return result;
}
''',
    "esp_netif_sntp.h": r'''
#pragma once
#include <esp_netif.h>
#include <esp_sntp.h>
struct esp_sntp_config_t { void (*sync_cb)(timeval*); };
#define ESP_NETIF_SNTP_DEFAULT_CONFIG(server) esp_sntp_config_t{nullptr}
inline bool managed = false;
inline esp_err_t esp_netif_sntp_init(const esp_sntp_config_t* config) {
  // Regression: deinit alone does not stop a raw Arduino SNTP client.
  assert(!enabled);
  managed = enabled = true;
  ++configurations;
  syncCallback = config->sync_cb;
  return ESP_OK;
}
inline esp_err_t esp_netif_sntp_sync_wait(unsigned long ms) {
  ticks += ms;
  if (completed) { assert(syncCallback); syncCallback(nullptr); }
  return completed ? ESP_OK : -1;
}
inline void esp_netif_sntp_deinit() {
  if (managed) { managed = enabled = false; syncCallback = nullptr; }
}
''',
    "lwip/apps/sntp.h": r'''
#pragma once
#include <Arduino.h>
inline void sntp_stop() { assert(coreLocked); enabled = false; }
''',
    "lwip/dns.h": r'''
#pragma once
#include <Arduino.h>
inline void dns_clear_cache() { assert(coreLocked); ++dnsClears; }
''',
    "esp_sntp.h": r'''
#pragma once
#include <Arduino.h>
constexpr int SNTP_SYNC_STATUS_COMPLETED = 1;
inline bool esp_sntp_enabled() { return enabled; }
inline int sntp_get_sync_status() { return completed ? SNTP_SYNC_STATUS_COMPLETED : 0; }
inline void (*syncCallback)(timeval*) = nullptr;
inline void sntp_set_time_sync_notification_cb(void (*cb)(timeval*)) { syncCallback = cb; }
''',
}

CHECK = r'''
#include <TrustedTime.h>
#include <esp_sntp.h>
#include <Arduino.h>
#include <Preferences.h>
#include <cassert>
#include <cstring>
int main() {
  // adopt(): the RTC baseline. Runs before the SNTP checks so the in-RAM floor
  // still starts at 0. Asserted on the floor, not on time(): settimeofday()
  // cannot move the clock of whatever host runs this check. Baselines come from
  // the host clock rather than fixed dates so the checks stay valid on any date,
  // and trustedNow() stays out of the sequence because it raises the floor to
  // the host clock, which would decide these adopts instead of the epoch under
  // test.
  storedFloor = 0;
  // A device with no RTC contributes no epoch, and an unset chip answers
  // 2000-01-01; neither may install a clock.
  trustedtime::adopt(0);
  trustedtime::adopt(946684800);
  assert(storedFloor == 0);

  // A crystal chip corrects a system clock that drifted ahead of it on the RC
  // oscillator through deep sleep or a software reset (EEGO A4: ~35 min ahead), even
  // over a floor that the drifting clock already persisted at sleep entry. Runs while
  // the in-RAM floor is still empty, as at boot.
  const int64_t host = static_cast<int64_t>(time(nullptr));
  // These checks need a plausible host date: fail loudly rather than skip them.
  assert(host >= 1735689600LL + 3 * 86400 && host <= 4102444800LL - 86400);
  {
    // A floor more than a day above the chip is not drift: the chip may not lower it.
    storedFloor = host - 2100 + 86400 + 60;
    trustedtime::adopt(host - 2100, true);
    assert(storedFloor == host - 2100 + 86400 + 60);
    storedFloor = host;
    trustedtime::adopt(host - 2100, true);
    assert(storedFloor == host - 2100);
    // The plain adopt() keeps the later clock: only a chip reading may pull it back.
    storedFloor = 0;
    trustedtime::adopt(host - 2100);
    assert(storedFloor >= host);
    // Past a day the chip is presumed stopped, and the later clock still wins.
    storedFloor = 0;
    trustedtime::adopt(host - 2 * 86400, true);
    assert(storedFloor >= host);
    // Once this boot trusts a time (the in-RAM floor), a chip reading never rewinds
    // below it: only the boot-time adopt, before anything read the clock, corrects.
    storedFloor = host;
    trustedtime::adopt(host - 2100, true);
    assert(storedFloor == host);
    storedFloor = 0;
  }

  // Deep-sleep wake: the system clock is live while the floor is still empty,
  // so a stale RTC must not rewind it. The host clock stands in for the one
  // deep sleep preserves, so it must be a plausible date with a day's room on
  // each side for the stale epoch and for the clock ticking under the read.
  const int64_t live = static_cast<int64_t>(time(nullptr));
  if (live >= 1735689600LL + 86400 && live <= 4102444800LL - 86400) {
    trustedtime::adopt(live - 86400);
    const int64_t after = static_cast<int64_t>(time(nullptr));
    // The clock adopt() actually read is somewhere in that window, so the floor
    // it wrote has to land in it too. A stale RTC would write live - 86400.
    if (after >= 1735689600LL && after <= 4102444800LL) {
      assert(storedFloor >= live && storedFloor <= after);
    }
  }

  // Ahead of any clock the host has, so the adopts below are decided by the
  // epoch under test; floored so they still mean something on a host whose own
  // clock is not a plausible date.
  const int64_t base = live > 1735689600LL ? live : 1735689600LL;
  const int64_t rtcNow = base + 3600;
  trustedtime::adopt(rtcNow);
  assert(storedFloor == rtcNow);

  // A lagging RTC must not move the floor: adopt() writes it only when the
  // epoch moves forward.
  trustedtime::adopt(rtcNow - 86400);
  assert(storedFloor == rtcNow);

  // A chip whose calendar runs a year past the floor we already trust is
  // faulty, not right. Still inside the 2100 window, so this is the lead check
  // and not the range check.
  trustedtime::adopt(rtcNow + 400 * 86400);
  assert(storedFloor == rtcNow);

  // Past the supported window (2100) a value is a fault, not a date, and the
  // floor never lowers again -- adopting it would lock out every real clock.
  trustedtime::adopt(4102444801);
  assert(storedFloor == rtcNow);

  trustedtime::adopt(rtcNow + 3600);
  assert(storedFloor == rtcNow + 3600);

  // init()'s floor restore must leave an adopted floor alone, and a clock the
  // floor already trusts is reported rather than pulled back to the host date.
  trustedtime::init();
  assert(trustedtime::trustedNow() >= rtcNow + 3600);
  assert(storedFloor == rtcNow + 3600);

  const char* zone = "EST5EDT,M3.2.0,M11.1.0";
  setenv("TZ", zone, 1);
  tzset();
  trustedtime::startSync();
  assert(configurations == 1 && strcmp(getenv("TZ"), zone) == 0);
  trustedtime::startSync();
  assert(configurations == 1);
  syncCallback = nullptr; // Existing HAL synchronization releases its SNTP service.
  trustedtime::startSync();
  assert(syncCallback != nullptr);
  // Each SNTP sync is taken once by the main loop, which then sets the RTC chip.
  assert(!trustedtime::takeSynced());
  syncCallback(nullptr);
  assert(trustedtime::takeSynced());
  assert(!trustedtime::takeSynced());
  // One wrong answer, five years ahead, was kept for good: the next right one takes it back.
  storedFloor = host + 5 * 31536000LL;
  trustedtime::init();
  assert(trustedtime::trustedNow() == storedFloor);
  assert(trustedtime::syncNow(200));
  assert(storedFloor >= host && storedFloor < host + 3600 && trustedtime::trustedNow() < host + 3600);
  assert(configurations == 2 && strcmp(getenv("TZ"), zone) == 0);
  assert(!enabled && dnsClears == 2);
  completed = false;
  assert(!trustedtime::syncNow(200));
  assert(!enabled && dnsClears == 4);
  assert(strcmp(getenv("TZ"), zone) == 0);
  unsetenv("TZ");
  enabled = false;
  trustedtime::startSync();
  assert(strcmp(getenv("TZ"), "UTC0") == 0);
  // A sync skipped because the chip is right stops the client startSync() left running,
  // under the lwIP lock (checked by the stubs); without a client it does nothing.
  assert(enabled);
  trustedtime::stopSync();
  assert(!enabled);
  trustedtime::stopSync();
  assert(!enabled);

  // The time of the chip's last NTP sync has its own key: it never moves the floor.
  const int64_t floorBefore = storedFloor;
  assert(trustedtime::chipSyncedAt() == 0);
  trustedtime::setChipSyncedAt(1798000000);
  assert(trustedtime::chipSyncedAt() == 1798000000 && storedFloor == floorBefore);
  trustedtime::setChipSyncedAt(0);
  assert(trustedtime::chipSyncedAt() == 0);
}
'''


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="trusted-time-test-") as directory:
        work = Path(directory)
        for name, content in STUBS.items():
            (work / name).parent.mkdir(parents=True, exist_ok=True)
            (work / name).write_text(content)
        (work / "check.cpp").write_text(CHECK)
        subprocess.run([
            "c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
            f"-I{work}", f"-I{ROOT / 'lib/TrustedTime'}",
            str(ROOT / "lib/TrustedTime/TrustedTime.cpp"), str(work / "check.cpp"),
            "-o", str(work / "check"),
        ], check=True)
        subprocess.run([str(work / "check")], check=True)
    print("TrustedTime clock and timezone checks passed")
