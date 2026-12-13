#!/usr/bin/env python3
"""Patch the fetched crossink-simulator package with shims the firmware needs.

The simulator package (lib_deps: uxjulia/crossink-simulator) trails the
firmware's HAL surface. Until the fixes land upstream, a cold build — CI, or a
fresh checkout — needs these shims applied to the fetched copy under
.pio/libdeps/<env>/simulator/. Each patch checks for its own marker first, so
the script is idempotent and turns into a no-op as upstream catches up.

Usage: python3 test/integration/ci/patch_simulator_package.py [env...]
       (default env: simulator)

Run `pio pkg install -e <env>` first so the package exists.
"""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

HALCLOCK_METHODS = """\
  bool hasCurrentTime() const { return true; }
  bool formatCurrentTime(char *buf, size_t bufSize, uint8_t, bool use12Hour) const {
    if (!buf || bufSize == 0) return false;
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    strftime(buf, bufSize, use12Hour ? "%I:%M" : "%H:%M", &t);
    return true;
  }
  bool syncSystemTimeFromNTP() { return false; }
"""

# Added with the CrossInk v1.6.1 alignment: status bars can hold a clock and a
# date, which the fork offers on every board. Patched on their own so a copy
# that already carries the methods above still gets them.
HALCLOCK_DISPLAY_METHODS = """\
  bool canDisplayTime() const { return true; }
  bool formatCurrentDate(char *buf, size_t bufSize,
                         uint8_t utcOffsetQuarterHoursBiased = 48,
                         DateFormat dateFormat = MONTH_DAY_YEAR_LONG,
                         char numericSeparator = '/') const {
    return formatDate(buf, bufSize, utcOffsetQuarterHoursBiased, dateFormat,
                      numericSeparator);
  }
"""

FIRMWARE_FLASH_STUBS = """\
Result validateOpenImageFile(HalFile &, size_t) {
  LOG_DBG(
      "FLASH",
      "[SIM] Firmware image validation is disabled in the native simulator");
  return Result::WRITE_FAIL;
}

Result flashValidatedFile(HalFile &, ProgressCb onProgress, void *ctx) {
  LOG_DBG("FLASH",
          "[SIM] Firmware flashing is not supported in the native simulator");
  if (onProgress)
    onProgress(1, 1, ctx);
  return Result::WRITE_FAIL;
}

uint16_t runningPartitionChipId() { return 0xFFFF; }

"""


# Directory listings that behave like a FAT card. The package returned raw
# readdir() order and resumed a walk by entry ordinal. readdir() order on ext4 is a
# hash order seeded per filesystem, and an entry created during a walk (SyncLog's
# /.crossink while Sync Clippings walks "/") shifted every later ordinal: the walk
# skipped a folder or visited one twice depending on the machine. On the device a
# directory position is a cluster and byte offset: existing entries never move, a
# new one takes a freed slot or the end. The simulator now keeps a slot table per
# directory with exactly those rules. Entries first seen together are ordered by
# birth time, then name; CROSSINK_SIM_DIR_ORDER=reverse or shuffle:<seed> orders
# them otherwise, so tests can check that sync results do not depend on order.
HALFILE_FAT_ORDER = """\
  // FAT-like slot table v2 (OrbitInk patch_simulator_package.py).
  std::vector<std::string> fatOrder;
  size_t fatNext = 0;
  bool fatLoaded = false;
  bool fatFailed = false;

  // Returns the clock used: "btime", or "ctime" where the filesystem has none.
  static const char *birthTime(const std::string &p, long long &sec, long &nsec) {
    sec = 0;
    nsec = 0;
#if defined(__APPLE__)
    struct stat st;
    if (::stat(p.c_str(), &st) == 0) {
      sec = st.st_birthtimespec.tv_sec;
      nsec = st.st_birthtimespec.tv_nsec;
    }
    return "btime";
#elif defined(__linux__) && defined(STATX_BTIME)
    struct statx sx;
    if (::statx(AT_FDCWD, p.c_str(), AT_SYMLINK_NOFOLLOW, STATX_BTIME | STATX_CTIME, &sx) == 0) {
      const bool btime = (sx.stx_mask & STATX_BTIME) && sx.stx_btime.tv_sec;
      const auto &t = btime ? sx.stx_btime : sx.stx_ctime;
      sec = t.tv_sec;
      nsec = t.tv_nsec;
      return btime ? "btime" : "ctime";
    }
    return "none";
#else
    struct stat st;
    if (::stat(p.c_str(), &st) == 0) sec = st.st_ctime;
    return "ctime";
#endif
  }

  // Order for entries first seen in the same listing.
  static void orderNewEntries(const std::string &dirPath, std::vector<std::string> &names) {
    struct Item {
      long long sec;
      long nsec;
      std::string name;
    };
    std::vector<Item> items;
    const bool trace = std::getenv("CROSSINK_SIM_DIR_ORDER_LOG");
    for (auto &name : names) {
      std::string child = dirPath;
      if (child.back() != '/') child += '/';
      child += name;
      Item item{0, 0, std::move(name)};
      const char *clock = birthTime(child, item.sec, item.nsec);
      if (trace)
        std::fprintf(stderr, "[SIMDIR] new %s %s=%lld.%09ld\\n", child.c_str(), clock, item.sec, item.nsec);
      items.push_back(std::move(item));
    }
    std::sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
      if (a.sec != b.sec) return a.sec < b.sec;
      if (a.nsec != b.nsec) return a.nsec < b.nsec;
      return a.name < b.name;
    });
    names.clear();
    for (auto &item : items) names.push_back(std::move(item.name));
    const char *order = std::getenv("CROSSINK_SIM_DIR_ORDER");
    if (order && std::strcmp(order, "reverse") == 0) std::reverse(names.begin(), names.end());
    if (order && std::strncmp(order, "shuffle:", 8) == 0) {
      uint32_t state = static_cast<uint32_t>(std::strtoul(order + 8, nullptr, 10)) * 2654435761u + 1u;
      for (const char c : dirPath) state = (state ^ static_cast<uint8_t>(c)) * 16777619u;
      for (size_t i = names.size(); i > 1; --i) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        std::swap(names[i - 1], names[state % i]);
      }
    }
  }

  void loadFatOrder() {
    static std::mutex slotsLock;
    static std::map<std::string, std::vector<std::string>> slotsByDir;
    fatLoaded = true;
    fatFailed = false;
    fatNext = 0;
    std::vector<std::string> present;
    rewinddir(dir);
    for (;;) {
      errno = 0;
      struct dirent *e = readdir(dir);
      if (!e) {
        fatFailed = errno != 0;
        break;
      }
      if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
      present.emplace_back(e->d_name);
    }
    std::lock_guard<std::mutex> guard(slotsLock);
    auto &slots = slotsByDir[path];
    std::vector<std::string> fresh;
    const bool trace = std::getenv("CROSSINK_SIM_DIR_ORDER_LOG");
    for (auto &slot : slots)
      if (!slot.empty() && std::find(present.begin(), present.end(), slot) == present.end()) {
        if (trace) std::fprintf(stderr, "[SIMDIR] freed %s/%s\\n", path.c_str(), slot.c_str());
        slot.clear();
      }
    for (const auto &name : present)
      if (std::find(slots.begin(), slots.end(), name) == slots.end()) fresh.push_back(name);
    orderNewEntries(path, fresh);
    size_t freeSlot = 0;
    for (auto &name : fresh) {
      while (freeSlot < slots.size() && !slots[freeSlot].empty()) ++freeSlot;
      if (trace) std::fprintf(stderr, "[SIMDIR] slot %s/%s = %zu\\n", path.c_str(), name.c_str(), freeSlot);
      if (freeSlot < slots.size())
        slots[freeSlot] = std::move(name);
      else
        slots.push_back(std::move(name));
    }
    fatOrder = slots;  // free slots stay as "": positions never shift
  }

  // Next slot, "" for a free one (skipped by the caller but counted, like a
  // deleted FAT entry); nullptr at the end.
  const char *nextEntryName() {
    if (!fatLoaded) loadFatOrder();
    return fatNext < fatOrder.size() ? fatOrder[fatNext++].c_str() : nullptr;
  }

"""


def patch(path: Path, marker: str | tuple[str, ...], transform) -> bool:
    """Apply ``transform`` unless ``marker`` is already present. True = changed.

    Pass several markers when upstream may carry the same fix in its own words.
    """
    text = path.read_text()
    markers = (marker,) if isinstance(marker, str) else marker
    if any(m in text for m in markers):
        return False
    updated = transform(text)
    if updated == text:
        raise SystemExit(f"anchor not found in {path}; upstream layout changed or an older "
                         "version of this patcher ran: reinstall the package (rm -rf "
                         ".pio/libdeps/<env>/simulator; pio pkg install -e <env>) or update this patcher")
    path.write_text(updated)
    return True


def replace_all(text: str, pairs) -> str:
    """Apply every (old, new) pair once; an anchor that is missing aborts."""
    for old, new in pairs:
        if old not in text:
            raise SystemExit(f"anchor not found: {old[:60]!r}; upstream layout changed or an "
                             "older version of this patcher ran: reinstall the package (rm -rf "
                             ".pio/libdeps/<env>/simulator; pio pkg install -e <env>) or update this patcher")
        text = text.replace(old, new, 1)
    return text


# Earlier versions of step 9, newest first: (marker, pairs that undo its edits).
# A package patched by one of them lacks the anchors the current step needs, so
# that version is taken back out first; a clone patched then needs no reinstall.
_STOCK_PAIRS = (
    ("      if (!impl->nextEntryName())\n        return false;\n",
     "      if (!readdir(impl->dir))\n        return false;\n"),
    ("    rewinddir(impl->dir);\n    impl->directoryPosition = 0;\n    impl->fatLoaded = false;\n",
     "    rewinddir(impl->dir);\n    impl->directoryPosition = 0;\n"),
    ("    const char *entryName = impl->nextEntryName();\n    if (!entryName) {\n      if (impl->fatFailed) {\n",
     "    errno = 0;\n    struct dirent *entry = readdir(impl->dir);\n    if (!entry) {\n      if (errno != 0) {\n"),
    ("    childFsPath += entryName;\n", "    childFsPath += entry->d_name;\n"),
)
OLD_FAT_ORDER_VERSIONS = (
    # ceb0275..a5f002a: slot table without the CROSSINK_SIM_DIR_ORDER_LOG trace.
    ("  // FAT-like slot table (OrbitInk patch_simulator_package.py).\n", _STOCK_PAIRS + (
        ("    if (!*entryName || strcmp(entryName, \".\") == 0 || strcmp(entryName, \"..\") == 0)\n"
         "      continue; // raw iteration",
         "    if (strcmp(entry->d_name, \".\") == 0 || strcmp(entry->d_name, \"..\") == 0)\n"
         "      continue; // raw iteration"),
        ("#include <map>\n#include <mutex>\n#include <vector>\n", "#include <vector>\n"),
    )),
    # 21f789b: birth-time snapshot per rewind.
    ("  // FAT-like listing order (OrbitInk patch_simulator_package.py).\n", _STOCK_PAIRS + (
        ("    if (strcmp(entryName, \".\") == 0 || strcmp(entryName, \"..\") == 0)\n      continue; // raw iteration",
         "    if (strcmp(entry->d_name, \".\") == 0 || strcmp(entry->d_name, \"..\") == 0)\n"
         "      continue; // raw iteration"),
    )),
)


def remove_old_fat_order(text: str) -> str:
    """Undo an earlier step 9 so the current one applies to the stock layout."""
    for marker, pairs in OLD_FAT_ORDER_VERSIONS:
        start = text.find(marker)
        if start < 0:
            continue
        end = text.find("  bool isDir() const { return dir != nullptr; }\n", start)
        if end < 0:
            raise SystemExit("old FAT-order patch found but its end is missing; reinstall the "
                             "package (rm -rf .pio/libdeps/<env>/simulator; pio pkg install -e <env>)")
        return replace_all(text[:start] + text[end:], pairs)
    return text

def patch_env(env: str) -> None:
    src = ROOT / ".pio" / "libdeps" / env / "simulator" / "src"
    if not src.is_dir():
        raise SystemExit(f"{src} missing; run `pio pkg install -e {env}` first")

    changed = []

    # 1. HalClock: the firmware's status bar and BookOrbit sync ask the wall
    #    clock through these; the host clock is always available.
    if patch(src / "HalClock.h", "syncSystemTimeFromNTP", lambda t: t.replace(
            "#include <cstdint>",
            "#include <cstdint>\n#include <ctime>", 1).replace(
            "  bool syncFromNTP();\n",
            "  bool syncFromNTP();\n" + HALCLOCK_METHODS, 1)):
        changed.append("HalClock methods")
    if patch(src / "HalClock.h", "canDisplayTime", lambda t: t.replace(
            "  bool syncFromNTP();\n",
            "  bool syncFromNTP();\n" + HALCLOCK_DISPLAY_METHODS, 1)):
        changed.append("HalClock display methods")

    # 2. startDeepSleep grew a keepPowerLatched flag (battery-latch boards);
    #    meaningless on a host, accepted and ignored.
    if patch(src / "HalPowerManager.h", "keepPowerLatched", lambda t: t.replace(
            "void startDeepSleep(HalGPIO &gpio) const;",
            "void startDeepSleep(HalGPIO &gpio, bool keepPowerLatched = false) const;", 1)):
        patch(src / "HalPowerManager.cpp", "startDeepSleep(HalGPIO &gpio, bool", lambda t: t.replace(
            "void HalPowerManager::startDeepSleep(HalGPIO &gpio) const {",
            "void HalPowerManager::startDeepSleep(HalGPIO &gpio, bool) const {", 1))
        changed.append("startDeepSleep(keepPowerLatched)")

    # 3. OTA flashing entry points the firmware links against; the simulator
    #    only ever reports "not supported".
    if patch(src / "simulator_firmware.cpp", "validateOpenImageFile", lambda t: t.replace(
            "namespace firmware_flash {",
            "class HalFile;\n\nnamespace firmware_flash {", 1).replace(
            "const char *resultName(Result r) {",
            FIRMWARE_FLASH_STUBS + "const char *resultName(Result r) {", 1)):
        changed.append("firmware_flash stubs")

    # 4. The firmware starts Wi-Fi scans asynchronously and treats anything but
    #    WIFI_SCAN_RUNNING (-1) as a failed start; the results are then read
    #    from scanComplete(), which already reports the fake networks.
    #    Upstream 4586bee fixes it too, spelled differently; the file defines
    #    WIFI_SCAN_RUNNING either way, so the name alone cannot be the marker.
    if patch(src / "WiFi.h", ("return -1; // WIFI_SCAN_RUNNING", "return async ? -1 :"), lambda t: t.replace(
            "    (void)async;\n    (void)show_hidden;",
            "    if (async)\n      return -1; // WIFI_SCAN_RUNNING\n    (void)show_hidden;", 1)):
        changed.append("async scanNetworks")

    # 5. CrossInk v2.0.0's web server times out idle WebSocket clients and sizes
    #    its per-client table with the real library's WEBSOCKETS_SERVER_CLIENT_MAX,
    #    which the simulator's stand-in header does not define (its client loop
    #    itself is device-only).
    if patch(src / "WebSocketsServer.h", "WEBSOCKETS_SERVER_CLIENT_MAX", lambda t: t.replace(
            '#include "WString.h"\n',
            '#include "WString.h"\n\n#ifndef WEBSOCKETS_SERVER_CLIENT_MAX\n'
            '#define WEBSOCKETS_SERVER_CLIENT_MAX 5\n#endif\n', 1)):
        changed.append("WebSockets client limit")

    # 6. Panel size override for profiles the package does not know (the
    #    EEGO A4, 768x552; the Metalio E-Ink 4 Plus, 1216x684):
    #    -DSIMULATOR_DISPLAY_WIDTH/HEIGHT. The 4 Plus frame buffer is 103,968
    #    bytes, past what the uint16_t row offsets in HalDisplay.cpp can address.
    if patch(src / "EInkDisplay.h", "SIMULATOR_DISPLAY_WIDTH", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_X3)\n  static constexpr uint16_t DISPLAY_WIDTH = 792;",
            "#if defined(SIMULATOR_DISPLAY_WIDTH) && defined(SIMULATOR_DISPLAY_HEIGHT)\n"
            "  static constexpr uint16_t DISPLAY_WIDTH = SIMULATOR_DISPLAY_WIDTH;\n"
            "  static constexpr uint16_t DISPLAY_HEIGHT = SIMULATOR_DISPLAY_HEIGHT;\n"
            "#elif defined(SIMULATOR_DEVICE_X3)\n  static constexpr uint16_t DISPLAY_WIDTH = 792;", 1)):
        changed.append("panel size override")
    if patch(src / "HalDisplay.cpp", "const uint32_t destOffset", lambda t: t.replace(
            "const uint16_t destOffset", "const uint32_t destOffset")):
        changed.append("32-bit frame buffer offsets")
    if patch(src / "HalDisplay.cpp", "SIMULATOR_WINDOW_TITLE", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_STICKY)\nstatic constexpr const char *WINDOW_TITLE",
            "#if defined(SIMULATOR_WINDOW_TITLE)\nstatic constexpr const char *WINDOW_TITLE = SIMULATOR_WINDOW_TITLE;\n"
            "#elif defined(SIMULATOR_DEVICE_STICKY)\nstatic constexpr const char *WINDOW_TITLE", 1)):
        changed.append("window title override")
    # The package crops 2 px off every edge of the window and its screenshots to mimic
    # an Xteink bezel. OrbitInk's profiles pass -DSIMULATOR_BEZEL_INSET_PX=0 so captures
    # are the native panel (552x768, 684x1216); the real bezels are the SDK profile's
    # viewableInsets, which the firmware already keeps clear.
    if patch(src / "HalDisplay.cpp", "SIMULATOR_BEZEL_INSET_PX", lambda t: t.replace(
            "static constexpr int SIMULATOR_BEZEL_INSET = 2;",
            "#ifndef SIMULATOR_BEZEL_INSET_PX\n#define SIMULATOR_BEZEL_INSET_PX 2\n#endif\n"
            "static constexpr int SIMULATOR_BEZEL_INSET = SIMULATOR_BEZEL_INSET_PX;", 1)):
        changed.append("bezel crop override")

    # 7. EEGO A4 board profile (-DSIMULATOR_DEVICE_EEGO_A4). The package only
    #    knows the Xteink boards and the Sticky, so the A4 build would otherwise
    #    compile as an X4 or X4 Pro. With this profile the firmware sees
    #    FREEINK_DEVICE_EEGO_A4=1 and every Xteink flag at 0, and the A4's
    #    hardware set from the SDK profile (freeink-sdk BoardConfig.h EEGO_A4):
    #    ESP32-S3 with PSRAM, touch with a Home key, LM3630A frontlight with
    #    warmth, PCF8563 clock, CW2015 gauge, USB Drive, SPI SD (not SDMMC), no
    #    tilt sensor. The panel size and window title come from the env flags.
    if patch(src / "BoardConfig.h", "SIMULATOR_DEVICE_EEGO_A4", lambda t: replace_all(t, (
            ("#if defined(SIMULATOR_DEVICE_STICKY)\n#define FREEINK_DEVICE_X4 0",
             "#if defined(SIMULATOR_DEVICE_EEGO_A4)\n"
             "#define FREEINK_DEVICE_X4 0\n#define FREEINK_DEVICE_X3 0\n"
             "#define FREEINK_DEVICE_X4PRO 0\n#define FREEINK_DEVICE_X4CLASSIC 0\n"
             "#define FREEINK_DEVICE_STICKY 0\n#define FREEINK_DEVICE_EEGO_A4 1\n"
             "#elif defined(SIMULATOR_DEVICE_STICKY)\n#define FREEINK_DEVICE_X4 0"),
            ("// Keep the simulator's BoardConfig contract aligned with the FreeInk SDK.",
             "#ifndef FREEINK_DEVICE_EEGO_A4\n#define FREEINK_DEVICE_EEGO_A4 0\n#endif\n\n"
             "// Keep the simulator's BoardConfig contract aligned with the FreeInk SDK."),
            ("(FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_STICKY)\n",
             "(FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_STICKY || \\\n"
             "   FREEINK_DEVICE_EEGO_A4)\n"),
            ("#define FREEINK_CAP_TOUCH (FREEINK_DEVICE_STICKY || FREEINK_DEVICE_X4PRO)",
             "#define FREEINK_CAP_TOUCH \\\n"
             "  (FREEINK_DEVICE_STICKY || FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_EEGO_A4)"),
            ("#define FREEINK_CAP_FRONTLIGHT (FREEINK_DEVICE_X4PRO)",
             "#define FREEINK_CAP_FRONTLIGHT (FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_EEGO_A4)"),
            ("#define FREEINK_CAP_WARMLIGHT (FREEINK_DEVICE_X4PRO)",
             "#define FREEINK_CAP_WARMLIGHT (FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_EEGO_A4)"),
            ("#define FREEINK_CAP_USB_MSC (FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC)",
             "#define FREEINK_CAP_USB_MSC \\\n"
             "  (FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_EEGO_A4)"),
            ("#define FREEINK_BATTERY_I2C_GAUGE \\\n  (FREEINK_DEVICE_X3 ||",
             "#define FREEINK_BATTERY_I2C_GAUGE \\\n  (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X3 ||"),
            ("#define FREEINK_CAP_RTC \\\n  (FREEINK_DEVICE_X3 ||",
             "#define FREEINK_CAP_RTC \\\n  (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X3 ||"),
            ("  Sticky,\n};", "  Sticky,\n  EegoA4,\n};"),
            ("inline constexpr BoardProfile STICKY = {Board::Sticky, \"sticky\"};\n",
             "inline constexpr BoardProfile STICKY = {Board::Sticky, \"sticky\"};\n"
             "inline constexpr BoardProfile EEGO_A4 = {Board::EegoA4, \"eego_a4\"};\n"),
            ("#if defined(SIMULATOR_DEVICE_STICKY)\ninline BoardProfile ACTIVE = STICKY;",
             "#if defined(SIMULATOR_DEVICE_EEGO_A4)\ninline BoardProfile ACTIVE = EEGO_A4;\n"
             "#elif defined(SIMULATOR_DEVICE_STICKY)\ninline BoardProfile ACTIVE = STICKY;"),
            ("  case Board::Sticky:\n    ACTIVE = STICKY;\n    return true;\n",
             "  case Board::Sticky:\n    ACTIVE = STICKY;\n    return true;\n"
             "  case Board::EegoA4:\n    ACTIVE = EEGO_A4;\n    return true;\n"),
            ("inline bool hasTouch() { return isX4Pro() || isSticky(); }\n"
             "inline bool hasHomeKey() { return isX4Pro(); }",
             "inline bool isEegoA4() { return ACTIVE.board == Board::EegoA4; }\n"
             "inline bool hasTouch() { return isX4Pro() || isSticky() || isEegoA4(); }\n"
             "inline bool hasHomeKey() { return isX4Pro() || isEegoA4(); }"),
            ))):
        patch(src / "HalGPIO.cpp", "SIMULATOR_DEVICE_EEGO_A4", lambda t: t.replace(
            "void HalGPIO::begin() {\n#if defined(SIMULATOR_DEVICE_STICKY)",
            "void HalGPIO::begin() {\n#if defined(SIMULATOR_DEVICE_EEGO_A4)\n"
            "  _deviceType = DeviceType::X4;\n"
            "  BoardConfig::selectDevice(BoardConfig::Board::EegoA4);\n"
            "#elif defined(SIMULATOR_DEVICE_STICKY)", 1))
        patch(src / "HalClock.cpp", "SIMULATOR_DEVICE_EEGO_A4", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_X3) || defined(SIMULATOR_DEVICE_X4_PRO) || \\\n",
            "#if defined(SIMULATOR_DEVICE_EEGO_A4) || defined(SIMULATOR_DEVICE_X3) || \\\n"
            "    defined(SIMULATOR_DEVICE_X4_PRO) || \\\n", 1))
        patch(src / "HalFrontlight.cpp", "isEegoA4", lambda t: t.replace(
            "return BoardConfig::isX4Pro();", "return BoardConfig::isX4Pro() || BoardConfig::isEegoA4();"))
        changed.append("EEGO A4 board profile")

    # 8. The EEGO A4 reader idles its UC8279C controller between section-build
    #    steps (HalDisplay::controllerIdle); the host panel has nothing to idle.
    if patch(src / "HalDisplay.h", "controllerIdle", lambda t: t.replace(
            "  void deepSleep();\n",
            "  void deepSleep();\n  void controllerIdle() {}\n", 1)):
        changed.append("HalDisplay::controllerIdle")

    # 9. Directory walks in FAT-like creation order (see HALFILE_FAT_ORDER).
    if patch(src / "HalStorage.cpp", "FAT-like slot table v2", lambda t: replace_all(remove_old_fat_order(t), (
            ("  bool isDir() const { return dir != nullptr; }\n",
             HALFILE_FAT_ORDER + "  bool isDir() const { return dir != nullptr; }\n"),
            ("      if (!readdir(impl->dir))\n        return false;\n",
             "      if (!impl->nextEntryName())\n        return false;\n"),
            ("    rewinddir(impl->dir);\n    impl->directoryPosition = 0;\n",
             "    rewinddir(impl->dir);\n    impl->directoryPosition = 0;\n    impl->fatLoaded = false;\n"),
            ("    errno = 0;\n    struct dirent *entry = readdir(impl->dir);\n    if (!entry) {\n      if (errno != 0) {\n",
             "    const char *entryName = impl->nextEntryName();\n    if (!entryName) {\n      if (impl->fatFailed) {\n"),
            ("    if (strcmp(entry->d_name, \".\") == 0 || strcmp(entry->d_name, \"..\") == 0)\n      continue; // raw iteration",
             "    if (!*entryName || strcmp(entryName, \".\") == 0 || strcmp(entryName, \"..\") == 0)\n      continue; // raw iteration"),
            ("#include <vector>\n", "#include <map>\n#include <mutex>\n#include <vector>\n"),
            ("    childFsPath += entry->d_name;\n", "    childFsPath += entryName;\n"),
    ))):
        changed.append("FAT-like directory order")

    if changed:
        print(f"[{env}] patched: {', '.join(changed)}")
    else:
        print(f"[{env}] package already carries every shim (upstream caught up?)")


def main() -> int:
    for env in sys.argv[1:] or ["eego-a4-simulator"]:
        patch_env(env)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
