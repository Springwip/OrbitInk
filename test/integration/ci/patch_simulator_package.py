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

import re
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
# directory with exactly those rules. Entries first seen together (those present
# when the folder is first listed, or created between two listings) are ordered by
# name, never by the host's file timestamps: those are coarse (ties) and differ
# between machines, which made the default order vary. So the default order is the
# same everywhere and CROSSINK_SIM_DIR_ORDER=reverse is its exact mirror;
# shuffle:<seed> gives other orders, so tests can check that sync results do not
# depend on order. CROSSINK_SIM_DIR_ORDER_LOG=1 prints each slot assignment.
HALFILE_FAT_ORDER = """\
  // FAT-like slot table v3 (OrbitInk patch_simulator_package.py).
  std::vector<std::string> fatOrder;
  size_t fatNext = 0;
  bool fatLoaded = false;
  bool fatFailed = false;

  // Order for entries first seen in the same listing.
  static void orderNewEntries(const std::string &dirPath, std::vector<std::string> &names) {
    std::sort(names.begin(), names.end());
    if (std::getenv("CROSSINK_SIM_DIR_ORDER_LOG"))
      for (const auto &name : names) std::fprintf(stderr, "[SIMDIR] new %s/%s\\n", dirPath.c_str(), name.c_str());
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


PANEL_SCREENSHOT = """\
// OrbitInk: a screenshot is built from pixelBuf, cropped and turned as
// presentIfNeeded() draws it, so it never depends on reading the GPU back.
GfxRenderer::Orientation screenshotOrientation = GfxRenderer::Portrait;

bool savePanelBmp(const std::string &path) {
  const GfxRenderer::Orientation orientation = screenshotOrientation;
  const int vw = SIMULATOR_VISIBLE_PANEL_WIDTH;
  const int vh = SIMULATOR_VISIBLE_PANEL_HEIGHT;
  const bool portrait = orientation == GfxRenderer::Portrait ||
                        orientation == GfxRenderer::PortraitInverted;
  const int scale = SIMULATOR_WINDOW_SCALE;
  const int width = (portrait ? vh : vw) * scale;
  const int height = (portrait ? vw : vh) * scale;
  std::vector<uint32_t> pixels(static_cast<size_t>(width) * height);
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      const int ox = x / scale;
      const int oy = y / scale;
      int px = ox;
      int py = oy;
      switch (orientation) {
      case GfxRenderer::Portrait: // drawn turned 90 degrees clockwise
        px = oy;
        py = vh - 1 - ox;
        break;
      case GfxRenderer::PortraitInverted: // drawn turned 90 degrees counter-clockwise
        px = vw - 1 - oy;
        py = ox;
        break;
      case GfxRenderer::LandscapeClockwise: // drawn turned 180 degrees
        px = vw - 1 - ox;
        py = vh - 1 - oy;
        break;
      default:
        break;
      }
      pixels[static_cast<size_t>(y) * width + x] =
          pixelBuf[(py + SIMULATOR_BEZEL_INSET) * HalDisplay::DISPLAY_WIDTH +
                   px + SIMULATOR_BEZEL_INSET];
    }
  }
  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormatFrom(
      pixels.data(), width, height, 32, width * sizeof(uint32_t),
      SDL_PIXELFORMAT_ARGB8888);
  if (!surface) {
    std::cerr << "[SIM] Cannot create screenshot surface: " << SDL_GetError()
              << std::endl;
    return false;
  }
  const bool saved = SDL_SaveBMP(surface, path.c_str()) == 0;
  if (!saved) {
    std::cerr << "[SIM] Cannot save screenshot " << path << ": "
              << SDL_GetError() << std::endl;
  } else {
    std::cerr << "[SIM] Saved screenshot: " << path << std::endl;
  }
  SDL_FreeSurface(surface);
  return saved;
}

"""


# Step 14 (beta.3 FLK-1/FLK-2): scripted input that survives a frozen host. See
# docs/development/smoke-modes.md "Scripted input timing (beta.3 FLK)".
SCRIPT_TIMING = r"""
// Scripted input timing (OrbitInk patch_simulator_package.py step 14, FLK).
// One scripted event per frame, unless the item starts with '=' ("same frame":
// it is delivered with the event before it at the same millisecond). A
// watchdog thread beats every 50 ms: when the whole process was frozen (a
// stopped or starved host), the rest of the script moves later by the frozen
// time, so gaps and long presses keep their length. A firmware that keeps its
// loop away from input while an event is due, a frame that burns too much CPU,
// or more than the capped total delay fails the run.
constexpr unsigned long kWatchdogBeatMs = 50;
constexpr unsigned long kFirmwareBlockLimitMs = 1000;
constexpr double kFrameCpuLimitMs = 1000.0;
constexpr unsigned long kScriptDelayCapMs = 10000;
constexpr int kScriptTimingFailure = 86;

unsigned long scriptShiftMs = 0;
unsigned long scriptShiftAccountedUntil = 0;
unsigned long previousScriptFrameMs = 0;
bool scriptFrameSeen = false;
double previousFrameCpuMs = 0.0;
std::atomic<unsigned long> watchdogBeatMs{0};
std::mutex frozenSpansMutex;
std::vector<std::pair<unsigned long, unsigned long>> frozenSpans;

double threadCpuMs() {
  timespec ts{};
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
  return static_cast<double>(ts.tv_sec) * 1000.0 +
         static_cast<double>(ts.tv_nsec) / 1e6;
}

void appendScriptSummary(const char *line) {
  const char *summary = std::getenv("GITHUB_STEP_SUMMARY");
  if (!summary || !*summary)
    return;
  FILE *file = std::fopen(summary, "a");
  if (!file)
    return;
  const char *label = std::getenv("ORBITINK_SIM_RUN_LABEL");
  const char *script = std::getenv("CROSSPOINT_SIM_INPUT_SCRIPT");
  if (label && *label)
    std::fprintf(file, "- simulator input script (%s): %s\n", label, line);
  else
    std::fprintf(file, "- simulator input script (%.40s...): %s\n",
                 script ? script : "", line);
  std::fclose(file);
}

[[noreturn]] void failScriptTiming(const char *reason) {
  std::printf("[SIMINPUT] FAIL: %s\n", reason);
  std::fflush(stdout);
  appendScriptSummary(reason);
  std::_Exit(kScriptTimingFailure);
}

void startInputWatchdog() {
  static bool started = false;
  if (started)
    return;
  started = true;
  watchdogBeatMs.store(millis());
  std::thread([] {
    unsigned long last = millis();
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(kWatchdogBeatMs));
      const unsigned long now = millis();
      if (now - last > kWatchdogBeatMs * 3) {
        std::lock_guard<std::mutex> lock(frozenSpansMutex);
        if (frozenSpans.size() >= 512)
          frozenSpans.erase(frozenSpans.begin());
        frozenSpans.emplace_back(last + kWatchdogBeatMs, now);
      }
      last = now;
      watchdogBeatMs.store(now);
    }
  }).detach();
}

unsigned long frozenWithin(unsigned long from, unsigned long to) {
  std::lock_guard<std::mutex> lock(frozenSpansMutex);
  unsigned long total = 0;
  for (const auto &span : frozenSpans) {
    const unsigned long start = std::max(from, span.first);
    const unsigned long end = std::min(to, span.second);
    if (end > start)
      total += end - start;
  }
  return total;
}

// Start of a frame: returns now, after the watchdog has recorded a freeze that
// may just have ended, and checks the CPU the previous frame used.
unsigned long scriptFrameStart(bool scriptActive) {
  if (!scriptActive)
    return millis();
  startInputWatchdog();
  for (int i = 0;
       i < 20 && millis() - watchdogBeatMs.load() > kWatchdogBeatMs * 2; ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  const unsigned long now = millis();
  const double cpu = threadCpuMs();
  if (scriptFrameSeen && cpu - previousFrameCpuMs > kFrameCpuLimitMs) {
    char reason[160];
    std::snprintf(reason, sizeof(reason),
                  "one frame used %.0f ms of CPU before %lu ms (limit %.0f ms)",
                  cpu - previousFrameCpuMs, now, kFrameCpuLimitMs);
    failScriptTiming(reason);
  }
  previousFrameCpuMs = cpu;
  return now;
}

// The first event of a frame: judge its lateness, and move the rest of the
// script by the time the host was frozen while it was due.
void accountScriptEvent(unsigned long atMs, unsigned long now) {
  const unsigned long due = atMs + scriptShiftMs;
  if (now <= due)
    return;
  const unsigned long blockFrom =
      scriptFrameSeen ? std::max(due, previousScriptFrameMs) : now;
  const unsigned long blocked =
      (now - blockFrom) - frozenWithin(blockFrom, now);
  if (blocked > kFirmwareBlockLimitMs) {
    char reason[200];
    std::snprintf(reason, sizeof(reason),
                  "the firmware loop read no input for %lu ms while the event "
                  "of %lu ms was due (limit %lu ms)",
                  blocked, atMs, kFirmwareBlockLimitMs);
    failScriptTiming(reason);
  }
  const unsigned long from = std::max(due, scriptShiftAccountedUntil);
  const unsigned long frozen = from < now ? frozenWithin(from, now) : 0;
  if (frozen == 0)
    return;
  scriptShiftMs += frozen;
  scriptShiftAccountedUntil = now;
  char line[160];
  std::snprintf(line, sizeof(line),
                "script delayed %lu ms at event %lu ms (total %lu ms)", frozen,
                atMs, scriptShiftMs);
  std::printf("[SIMINPUT] %s\n", line);
  std::fflush(stdout);
  appendScriptSummary(line);
  if (scriptShiftMs > kScriptDelayCapMs) {
    char reason[160];
    std::snprintf(reason, sizeof(reason),
                  "script delay cap exceeded: %lu ms of host freezes (cap %lu "
                  "ms)",
                  scriptShiftMs, kScriptDelayCapMs);
    failScriptTiming(reason);
  }
}

// End of a frame. ORBITINK_SIM_TEST_LOOP_STALL=busy:<ms>@<at> or
// sleep:<ms>@<at> (tests of this step only) stalls the loop once, like a
// firmware that spins or blocks.
void scriptFrameEnd(bool scriptActive, unsigned long now) {
  if (!scriptActive)
    return;
  previousScriptFrameMs = now;
  scriptFrameSeen = true;
  static bool parsed = false;
  static bool pending = false;
  static bool busy = false;
  static unsigned long stallMs = 0;
  static unsigned long stallAt = 0;
  if (!parsed) {
    parsed = true;
    const char *spec = std::getenv("ORBITINK_SIM_TEST_LOOP_STALL");
    char kind[8] = {};
    if (spec && std::sscanf(spec, "%7[a-z]:%lu@%lu", kind, &stallMs,
                            &stallAt) == 3) {
      busy = std::strcmp(kind, "busy") == 0;
      pending = busy || std::strcmp(kind, "sleep") == 0;
    }
  }
  if (!pending || now < stallAt)
    return;
  pending = false;
  std::printf("[SIMINPUT] test stall: %s %lu ms\n", busy ? "busy" : "sleep",
              stallMs);
  std::fflush(stdout);
  if (busy) {
    const double start = threadCpuMs();
    while (threadCpuMs() - start < static_cast<double>(stallMs)) {
    }
  } else {
    std::this_thread::sleep_for(std::chrono::milliseconds(stallMs));
  }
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
_SLOT_TABLE_PAIRS = _STOCK_PAIRS + (
        ("    if (!*entryName || strcmp(entryName, \".\") == 0 || strcmp(entryName, \"..\") == 0)\n"
         "      continue; // raw iteration",
         "    if (strcmp(entry->d_name, \".\") == 0 || strcmp(entry->d_name, \"..\") == 0)\n"
         "      continue; // raw iteration"),
        ("#include <map>\n#include <mutex>\n#include <vector>\n", "#include <vector>\n"),
)
OLD_FAT_ORDER_VERSIONS = (
    # ecabe77: slot table ordering new entries by host birth time, with the trace.
    ("  // FAT-like slot table v2 (OrbitInk patch_simulator_package.py).\n", _SLOT_TABLE_PAIRS),
    # ceb0275..a5f002a: the same without the CROSSINK_SIM_DIR_ORDER_LOG trace.
    ("  // FAT-like slot table (OrbitInk patch_simulator_package.py).\n", _SLOT_TABLE_PAIRS),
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
    if patch(src / "HalClock.h", "refreshSystemTimeFromNTP", lambda t: t.replace(
            "  bool syncFromNTP();\n",
            "  bool syncFromNTP();\n"
            "  // The six-hour skip lives in the device HAL: the host clock is always right.\n"
            "  bool refreshSystemTimeFromNTP() { return syncSystemTimeFromNTP(); }\n", 1)):
        changed.append("HalClock NTP refresh")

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
    # 3b. The flasher reads the written slot back before the boot switch: the
    #     validated image's digest now travels from validateOpenImageFile() to
    #     flashValidatedFile(), and resultName() is defined inline in
    #     network/FirmwareImageCheck.h (host tests use it), so the package's own
    #     definition would be a second one.
    if patch(src / "simulator_firmware.cpp", "const ImageDigest &", lambda t: re.sub(
            r"const char \*resultName\(Result r\) \{\n.*?\n\}\n(?=\} // namespace firmware_flash)", "",
            replace_all(t, (
                ("Result validateOpenImageFile(HalFile &, size_t) {",
                 "Result validateOpenImageFile(HalFile &, size_t, ImageDigest *) {"),
                ("Result flashValidatedFile(HalFile &, ProgressCb onProgress, void *ctx) {",
                 "Result flashValidatedFile(HalFile &, const ImageDigest &, ProgressCb onProgress,\n"
                 "                          void *ctx) {"),
            )), count=1, flags=re.S)):
        changed.append("firmware_flash read-back signatures")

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

    # The reader's web server hands the path over as the client sent it: handlers decode it
    # themselves, and decoding it here too hid that "+" was read as a space over WebDAV.
    if patch(src / "WebServer.cpp", "path = target.substr(0, queryStart)", lambda t: t.replace(
            "path = urlDecodeStd(target.substr(0, queryStart))", "path = target.substr(0, queryStart)", 1)):
        changed.append("raw request path")

    # 6. Panel size override for profiles the package does not know (the
    #    EEGO A4, 768x552; the Metalio E-Ink 4 Plus, 1216x684):
    #    -DSIMULATOR_DISPLAY_WIDTH/HEIGHT. The package's own Metalio profile
    #    (d32dbe7, SIMULATOR_DEVICE_METALIO_EINK4_PLUS) is not used: OrbitInk's 4 Plus
    #    simulator keeps the A4's host profile (Back, Left and Right keys, Home key; see 7)
    #    on the 4 Plus panel. The frame buffer offsets are already size_t upstream (d32dbe7).
    if patch(src / "EInkDisplay.h", "SIMULATOR_DISPLAY_WIDTH", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n  static constexpr uint16_t DISPLAY_WIDTH = 1216;",
            "#if defined(SIMULATOR_DISPLAY_WIDTH) && defined(SIMULATOR_DISPLAY_HEIGHT)\n"
            "  static constexpr uint16_t DISPLAY_WIDTH = SIMULATOR_DISPLAY_WIDTH;\n"
            "  static constexpr uint16_t DISPLAY_HEIGHT = SIMULATOR_DISPLAY_HEIGHT;\n"
            "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n  static constexpr uint16_t DISPLAY_WIDTH = 1216;", 1)):
        changed.append("panel size override")
    if patch(src / "HalDisplay.cpp", "SIMULATOR_WINDOW_TITLE", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\nstatic constexpr const char *WINDOW_TITLE",
            "#if defined(SIMULATOR_WINDOW_TITLE)\nstatic constexpr const char *WINDOW_TITLE = SIMULATOR_WINDOW_TITLE;\n"
            "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\nstatic constexpr const char *WINDOW_TITLE", 1)):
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
    #    The 4 Plus simulator uses the same host keys and Home key, but passes
    #    -DFREEINK_DEVICE_METALIO_EINK4_PLUS=1 like its device build: the firmware then
    #    sees that model alone, with its own margins, defaults and settings.
    if patch(src / "BoardConfig.h", "SIMULATOR_DEVICE_EEGO_A4", lambda t: replace_all(t, (
            ("#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n#define FREEINK_DEVICE_X4 0",
             "#if defined(SIMULATOR_DEVICE_EEGO_A4)\n"
             "#define FREEINK_DEVICE_X4 0\n#define FREEINK_DEVICE_X3 0\n"
             "#define FREEINK_DEVICE_X4PRO 0\n#define FREEINK_DEVICE_X4CLASSIC 0\n"
             "#define FREEINK_DEVICE_STICKY 0\n"
             "#if FREEINK_DEVICE_METALIO_EINK4_PLUS\n#define FREEINK_DEVICE_EEGO_A4 0\n"
             "#else\n#define FREEINK_DEVICE_EEGO_A4 1\n#endif\n"
             "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n#define FREEINK_DEVICE_X4 0"),
            ("#ifdef SIMULATOR_DEVICE_METALIO_EINK4_PLUS\n#define FREEINK_DEVICE_METALIO_EINK4_PLUS 1\n#else\n",
             "#if FREEINK_DEVICE_METALIO_EINK4_PLUS\n// Given by the build flags, as in the device build.\n"
             "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n#define FREEINK_DEVICE_METALIO_EINK4_PLUS 1\n#else\n"),
            ("// Keep the simulator's BoardConfig contract aligned with the FreeInk SDK.",
             "#ifndef FREEINK_DEVICE_EEGO_A4\n#define FREEINK_DEVICE_EEGO_A4 0\n#endif\n\n"
             "// Keep the simulator's BoardConfig contract aligned with the FreeInk SDK."),
            ("(FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_STICKY)\n",
             "(FREEINK_DEVICE_X4PRO || FREEINK_DEVICE_X4CLASSIC || FREEINK_DEVICE_STICKY || \\\n"
             "   FREEINK_DEVICE_EEGO_A4)\n"),
            ("#define FREEINK_CAP_TOUCH (FREEINK_DEVICE_STICKY || FREEINK_DEVICE_X4PRO ||",
             "#define FREEINK_CAP_TOUCH (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_STICKY || FREEINK_DEVICE_X4PRO ||"),
            ("#define FREEINK_CAP_FRONTLIGHT (FREEINK_DEVICE_X4PRO ||",
             "#define FREEINK_CAP_FRONTLIGHT (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X4PRO ||"),
            ("#define FREEINK_CAP_WARMLIGHT (FREEINK_DEVICE_X4PRO ||",
             "#define FREEINK_CAP_WARMLIGHT (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X4PRO ||"),
            ("#define FREEINK_CAP_USB_MSC (FREEINK_DEVICE_X4PRO ||",
             "#define FREEINK_CAP_USB_MSC (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X4PRO ||"),
            ("#define FREEINK_BATTERY_I2C_GAUGE \\\n  (FREEINK_DEVICE_X3 ||",
             "#define FREEINK_BATTERY_I2C_GAUGE \\\n  (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X3 ||"),
            ("#define FREEINK_CAP_RTC \\\n  (FREEINK_DEVICE_X3 ||",
             "#define FREEINK_CAP_RTC \\\n  (FREEINK_DEVICE_EEGO_A4 || FREEINK_DEVICE_X3 ||"),
            ("  MetalioEInk4Plus,\n};", "  MetalioEInk4Plus,\n  EegoA4,\n};"),
            ("inline constexpr BoardProfile STICKY = {Board::Sticky, \"sticky\"};\n",
             "inline constexpr BoardProfile STICKY = {Board::Sticky, \"sticky\"};\n"
             "inline constexpr BoardProfile EEGO_A4 = {Board::EegoA4, \"eego_a4\"};\n"),
            ("#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\ninline constexpr BoardProfile DEFAULT_DEVICE",
             "#if defined(SIMULATOR_DEVICE_EEGO_A4)\ninline constexpr BoardProfile DEFAULT_DEVICE = EEGO_A4;\n"
             "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\ninline constexpr BoardProfile DEFAULT_DEVICE"),
            ("  case Board::Sticky:\n    ACTIVE = STICKY;\n    return true;\n",
             "  case Board::Sticky:\n    ACTIVE = STICKY;\n    return true;\n"
             "  case Board::EegoA4:\n    ACTIVE = EEGO_A4;\n    return true;\n"),
            ("inline bool hasTouch() { return isX4Pro() || isSticky() || isMetalioEInk4Plus(); }\n"
             "inline bool hasHomeKey() { return isX4Pro() || isMetalioEInk4Plus(); }\n"
             "inline bool hasPwmFrontlight() { return isX4Pro() || isMetalioEInk4Plus(); }",
             "inline bool isEegoA4() { return ACTIVE.board == Board::EegoA4; }\n"
             "inline bool hasTouch() { return isX4Pro() || isSticky() || isMetalioEInk4Plus() || isEegoA4(); }\n"
             "inline bool hasHomeKey() { return isX4Pro() || isMetalioEInk4Plus() || isEegoA4(); }\n"
             "inline bool hasPwmFrontlight() { return isX4Pro() || isMetalioEInk4Plus() || isEegoA4(); }"),
            ))):
        patch(src / "HalGPIO.cpp", "SIMULATOR_DEVICE_EEGO_A4", lambda t: t.replace(
            "void HalGPIO::begin() {\n#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)",
            "void HalGPIO::begin() {\n#if defined(SIMULATOR_DEVICE_EEGO_A4)\n"
            "  _deviceType = DeviceType::X4;\n"
            "  BoardConfig::selectDevice(BoardConfig::Board::EegoA4);\n"
            "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)", 1))
        patch(src / "HalClock.cpp", "SIMULATOR_DEVICE_EEGO_A4", lambda t: t.replace(
            "#if defined(SIMULATOR_DEVICE_X3) || defined(SIMULATOR_DEVICE_X4_PRO) || \\\n",
            "#if defined(SIMULATOR_DEVICE_EEGO_A4) || defined(SIMULATOR_DEVICE_X3) || \\\n"
            "    defined(SIMULATOR_DEVICE_X4_PRO) || \\\n", 1))
        changed.append("EEGO A4 board profile")

    # 8. The EEGO A4 reader idles its UC8279C controller between section-build
    #    steps (HalDisplay::controllerIdle); the host panel has nothing to idle.
    if patch(src / "HalDisplay.h", "controllerIdle", lambda t: t.replace(
            "  void deepSleep();\n",
            "  void deepSleep();\n  void controllerIdle() {}\n", 1)):
        changed.append("HalDisplay::controllerIdle")

    # 9. Directory walks in FAT-like creation order (see HALFILE_FAT_ORDER).
    if patch(src / "HalStorage.cpp", "FAT-like slot table v3", lambda t: replace_all(remove_old_fat_order(t), (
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

    # 10. mkdir like SdFat (beta.3 n° 13, SIM-1): the last component is created with
    #     O_CREAT|O_EXCL, so mkdir on an existing folder FAILS on the card; parents are only
    #     created with pFlag. ensureDirectoryExists keeps accepting an existing folder, as the
    #     SDK's SDCardManager does.
    if patch(src / "HalStorage.cpp", "SdFat-like mkdir", lambda t: replace_all(t, (
            ("bool HalStorage::mkdir(const char *path, const bool /*pFlag*/) {",
             "bool HalStorage::mkdir(const char *path, const bool pFlag) { // SdFat-like mkdir"),
            ("  // Create all intermediate directories (mkdir -p semantics).\n"
             "  for (size_t i = 1; i < full.size(); ++i) {\n"
             "    if (full[i] == '/') {\n",
             "  // Intermediate directories only with pFlag; the last one must be new (O_EXCL).\n"
             "  for (size_t i = 1; pFlag && i < full.size(); ++i) {\n"
             "    if (full[i] == '/') {\n"),
            ("  return ::mkdir(full.c_str(), 0777) == 0 || errno == EEXIST;\n}",
             "  return ::mkdir(full.c_str(), 0777) == 0;\n}"),
            ("bool HalStorage::ensureDirectoryExists(const char *path) { return mkdir(path); }",
             "bool HalStorage::ensureDirectoryExists(const char *path) {\n"
             "  struct stat st;\n"
             "  const std::string full = resolveStoragePath(path);\n"
             "  if (!full.empty() && stat(full.c_str(), &st) == 0) return S_ISDIR(st.st_mode);\n"
             "  return mkdir(path);\n}"),
    ))):
        changed.append("SdFat-like mkdir")

    # 11. HalPowerManager::batteryPercentageKnown (SDK-1-b): the host battery is always read.
    if patch(src / "HalPowerManager.h", "batteryPercentageKnown", lambda t: t.replace(
            "  uint16_t getBatteryPercentage() const;\n",
            "  uint16_t getBatteryPercentage() const;\n  bool batteryPercentageKnown() const { return true; }\n", 1)):
        changed.append("HalPowerManager::batteryPercentageKnown")

    # 12. Screenshots from the panel pixels, not from the SDL renderer (beta.3 DC-CI). On CI
    #     runners SDL_RenderReadPixels returned an all-black window under both the offscreen
    #     driver and Xvfb, so every capture (gallery, drop cap test) was black. The panel
    #     buffer is cropped and turned exactly as presentIfNeeded() draws it.
    if patch(src / "HalDisplay.cpp", "savePanelBmp", lambda t: replace_all(t, (
            ("void captureDueScreenshots() {", PANEL_SCREENSHOT + "void captureDueScreenshots() {"),
            ("    event.handled = true;\n    saveRendererBmp(event.path);",
             "    event.handled = true;\n    savePanelBmp(event.path);"),
            ("  if (screenshotDue) {\n    captureDueScreenshots();",
             "  if (screenshotDue) {\n    screenshotOrientation = orientation;\n    captureDueScreenshots();"),
    ))):
        changed.append("screenshots from the panel pixels")

    # 13. Extra trusted roots for the simulator's SecureNet client only (beta.3 PLG-1): the
    #     OpenSSL SecureClient also trusts the PEM file named by ORBITINK_SIM_TRUSTED_ROOTS, as
    #     the device trusts the roots of /.orbitink/certs/. SSL_CERT_FILE cannot stand in for
    #     it: curl (the simulator's HTTPClient and verified downloads) reads it too, and tests
    #     need curl to keep refusing a certificate that only SecureNet was told to trust.
    if patch(src / "SecureClient.cpp", "ORBITINK_SIM_TRUSTED_ROOTS", lambda t: replace_all(t, (
            ("#include <csignal>\n", "#include <csignal>\n#include <cstdlib>\n"),
            ("    } else if (SSL_CTX_set_default_verify_paths(ctx) != 1) {\n      stop();\n      return 0;\n    }\n",
             "    } else if (SSL_CTX_set_default_verify_paths(ctx) != 1) {\n      stop();\n      return 0;\n"
             "    } else if (const char *extraRoots = std::getenv(\"ORBITINK_SIM_TRUSTED_ROOTS\")) {\n"
             "      if (*extraRoots &&\n"
             "          SSL_CTX_load_verify_locations(ctx, extraRoots, nullptr) != 1) {\n"
             "        ERR_clear_error();\n"
             "        stop();\n"
             "        return 0;\n"
             "      }\n"
             "    }\n"),
    ))):
        changed.append("SecureNet extra roots (ORBITINK_SIM_TRUSTED_ROOTS)")

    #     ORBITINK_SIM_HTTPS_PORT sends every https connection of that client to this local
    #     port, whatever the host: the smoke tests serve their asset files there and never
    #     reach the Internet. The certificate is still checked against the host asked for.
    if patch(src / "SecureClient.cpp", "ORBITINK_SIM_HTTPS_PORT", lambda t: replace_all(t, (
            ("  if (!_transport.connect(host, port) || abortRequested()) {\n",
             "  const char *localPort = std::getenv(\"ORBITINK_SIM_HTTPS_PORT\");\n"
             "  const int opened =\n"
             "      localPort ? _transport.connect(\"127.0.0.1\", static_cast<uint16_t>(std::atoi(localPort)))\n"
             "                : _transport.connect(host, port);\n"
             "  if (!opened || abortRequested()) {\n"),
    ))):
        changed.append("SecureNet local server (ORBITINK_SIM_HTTPS_PORT)")

    # 14. Scripted input that survives a frozen host (beta.3 FLK-1/FLK-2, under the
    #     controllers' conditions; tests test_sim_input_timing.py). The package
    #     delivered every due event in one frame, so a host stall dropped four presses into
    #     one frame (a device never sees that). Now: one event per frame ('=' keeps an item
    #     with the event before it), the rest of the script moves by the time the whole
    #     process was frozen, and a firmware that stalls its own loop fails the run.
    if patch(src / "HalGPIO.cpp", "Scripted input timing", lambda t: replace_all(t, (
            ("#include <algorithm>\n#include <atomic>\n",
             "#include <algorithm>\n#include <atomic>\n#include <chrono>\n#include <cstring>\n"
             "#include <ctime>\n#include <mutex>\n#include <thread>\n#include <utility>\n"),
            ("  bool handled = false;\n};\n",
             "  bool handled = false;\n  bool sameFrame = false;\n};\n"),
            ("    const std::string item = spec.substr(\n"
             "        start, end == std::string::npos ? std::string::npos : end - start);\n",
             "    std::string item = spec.substr(\n"
             "        start, end == std::string::npos ? std::string::npos : end - start);\n"
             "    const bool sameFrame = !item.empty() && item[0] == '=';\n"
             "    if (sameFrame)\n      item.erase(0, 1);\n"
             "    const size_t firstEvent = syntheticEvents.size();\n"),
            ("\n    if (end == std::string::npos)\n      break;\n    start = end + 1;\n  }\n\n"
             "  std::sort(syntheticEvents.begin(), syntheticEvents.end(),\n"
             "            [](const SyntheticEvent &a, const SyntheticEvent &b) {\n"
             "              return a.atMs < b.atMs;\n            });\n}\n",
             "\n    for (size_t i = firstEvent; i < syntheticEvents.size(); ++i)\n"
             "      syntheticEvents[i].sameFrame = sameFrame;\n"
             "    if (end == std::string::npos)\n      break;\n    start = end + 1;\n  }\n\n"
             "  std::stable_sort(syntheticEvents.begin(), syntheticEvents.end(),\n"
             "                   [](const SyntheticEvent &a, const SyntheticEvent &b) {\n"
             "                     return a.atMs < b.atMs;\n                   });\n"
             "  for (size_t i = 1; i < syntheticEvents.size(); ++i) {\n"
             "    if (syntheticEvents[i].atMs == syntheticEvents[i - 1].atMs &&\n"
             "        !syntheticEvents[i].sameFrame)\n"
             "    {\n"
             "      char line[96];\n"
             "      std::snprintf(line, sizeof(line), \"same-ms events at %lu ms go to successive frames\",\n"
             "                    syntheticEvents[i].atMs);\n"
             "      std::printf(\"[SIMINPUT] %s\\n\", line);\n"
             "      appendScriptSummary(line);\n"
             "    }\n"
             "  }\n  std::fflush(stdout);\n}\n"),
            ("void initializeSyntheticEvents() {", SCRIPT_TIMING + "void initializeSyntheticEvents() {"),
            ("  initializeSyntheticEvents();\n  const unsigned long now = millis();\n"
             "  for (auto &event : syntheticEvents) {\n"
             "    if (event.handled || event.atMs > now)\n      continue;\n"
             "    event.handled = true;\n",
             "  initializeSyntheticEvents();\n"
             "  const bool scriptActive =\n"
             "      std::any_of(syntheticEvents.begin(), syntheticEvents.end(),\n"
             "                  [](const SyntheticEvent &e) { return !e.handled; });\n"
             "  const unsigned long now = scriptFrameStart(scriptActive);\n"
             "  bool delivered = false;\n  unsigned long deliveredAt = 0;\n"
             "  for (auto &event : syntheticEvents) {\n"
             "    if (event.handled)\n      continue;\n"
             "    if (event.atMs + scriptShiftMs > now)\n      break;\n"
             "    if (delivered && !(event.sameFrame && event.atMs == deliveredAt))\n      break;\n"
             "    if (!delivered)\n      accountScriptEvent(event.atMs, now);\n"
             "    delivered = true;\n    deliveredAt = event.atMs;\n"
             "    event.handled = true;\n"),
            ("      quitRequested.store(true);\n      break;\n    }\n  }\n}\n\n} // namespace\n",
             "      quitRequested.store(true);\n      break;\n    }\n  }\n"
             "  scriptFrameEnd(scriptActive, now);\n}\n\n} // namespace\n\n"
             "unsigned long simulatorInputScriptShiftMs() { return scriptShiftMs; }\n"),
    ))):
        patch(src / "HalGPIO.h", "simulatorInputScriptShiftMs", lambda t: t.replace(
            "extern HalGPIO gpio; // Singleton\n",
            "extern HalGPIO gpio; // Singleton\n\n"
            "// How much later than written the input script now runs: the time the host was\n"
            "// frozen while scripted events were due (patch_simulator_package.py step 14).\n"
            "unsigned long simulatorInputScriptShiftMs();\n", 1))
        changed.append("scripted input timing (one event per frame, frozen-host shift)")

    # 15. Scripted taps inside the renderer viewport (beta.3 n° 41). With a screen calibration
    #     wider than the design insets (n° 9), the firmware draws and reads touches in a
    #     smaller logical viewport offset from the panel corner (GfxRenderer::tapToLogical
    #     subtracts getViewportX/Y). Script coordinates are in those viewport pixels, so the
    #     offset is added back before the panel mapping, and the pixel is rounded, not cut
    #     (200 / 727 * 727 came back as 199).
    if patch(src / "HalGPIO.cpp", "renderer.getViewportX() +", lambda t: replace_all(t, (
            ("  const int lx = static_cast<int>(clamp01(logicalNx) *",
             "  const int lx = renderer.getViewportX() + static_cast<int>(std::lround(clamp01(logicalNx) *"),
            ("                                  static_cast<float>(logicalWidth - 1));",
             "                                  static_cast<float>(logicalWidth - 1)));"),
            ("  const int ly = static_cast<int>(clamp01(logicalNy) *",
             "  const int ly = renderer.getViewportY() + static_cast<int>(std::lround(clamp01(logicalNy) *"),
            ("                                  static_cast<float>(logicalHeight - 1));",
             "                                  static_cast<float>(logicalHeight - 1)));"),
    ))):
        changed.append("scripted taps in the renderer viewport")

    # 16. The Metalio E-Ink 4 Plus keys (beta.3 n° 39, SIM-P). OrbitInk's 4 Plus simulator
    #     keeps the A4 profile (step 7), whose Back, Left and Right keys the 4 Plus lacks.
    #     ORBITINK_SIM_DEVICE_KEYS=metalio-4plus applies the package's own 4 Plus key rule
    #     (d32dbe7: BOOT as Confirm, volume Up/Down, Power; the Home key stays): every other
    #     key is ignored, from the keyboard and from the input script alike.
    if patch(src / "HalGPIO.cpp", "ORBITINK_SIM_DEVICE_KEYS", lambda t: replace_all(t, (
            ("bool buttonAvailable(int button) {\n",
             "static bool orbitinkMetalio4PlusKeys() {\n"
             "  static const bool on = [] {\n"
             "    const char *keys = std::getenv(\"ORBITINK_SIM_DEVICE_KEYS\");\n"
             "    return keys && std::strcmp(keys, \"metalio-4plus\") == 0;\n"
             "  }();\n"
             "  return on;\n"
             "}\n\n"
             "bool buttonAvailable(int button) {\n"),
            ("  return !BoardConfig::isMetalioEInk4Plus() || button == HalGPIO::BTN_CONFIRM ||",
             "  return !(BoardConfig::isMetalioEInk4Plus() || orbitinkMetalio4PlusKeys()) ||\n"
             "         button == HalGPIO::BTN_CONFIRM ||"),
    ))):
        changed.append("Metalio 4 Plus keys (ORBITINK_SIM_DEVICE_KEYS)")

    # 17. heap_caps_calloc (beta.6 images): the FreeInk SDK progressive JPEG decoder
    #     allocates its zeroed coefficient store with it. Same pools and accounting
    #     as heap_caps_malloc; an overflowing count * size fails like on the device.
    if patch(src / "esp_heap_caps.h", "heap_caps_calloc", lambda t: t.replace(
            "inline void heap_caps_free(void *pointer) { simulator_heap::release(pointer); }\n",
            "inline void heap_caps_free(void *pointer) { simulator_heap::release(pointer); }\n"
            "inline void *heap_caps_calloc(const size_t count, const size_t bytes,\n"
            "                              const uint32_t caps) {\n"
            "  if (bytes != 0 && count > static_cast<size_t>(-1) / bytes) return nullptr;\n"
            "  void *pointer = simulator_heap::allocate(count * bytes, caps);\n"
            "  if (pointer != nullptr) std::memset(pointer, 0, count * bytes);\n"
            "  return pointer;\n"
            "}\n", 1)):
        changed.append("heap_caps_calloc")

    # 18. 16-level images (HalDisplay::displayGray16Image): the interface greys of the
    #     Metalio E-Ink 4 Plus. The panel shows every level evenly, which a real one does not.
    if patch(src / "HalDisplay.h", "displayGray16Image", lambda t: t.replace(
            "  void displayBufferAsync(RefreshMode mode = RefreshMode::FAST_REFRESH);\n",
            "  void displayBufferAsync(RefreshMode mode = RefreshMode::FAST_REFRESH);\n"
            "  bool displayGray16Image(const uint8_t *levels, RefreshMode mode,\n"
            "                          bool turnOffScreen = false);\n", 1)):
        changed.append("HalDisplay::displayGray16Image")
    patch(src / "HalDisplay.cpp", "displayGray16Image", lambda t: t.replace(
        "void HalDisplay::waitRefreshComplete() {}\n",
        "bool HalDisplay::displayGray16Image(const uint8_t *levels, RefreshMode, bool) {\n"
        "  if (!levels)\n    return false;\n"
        "  snapshotBwBase(getFrameBuffer());\n"
        "  for (int y = 0; y < DISPLAY_HEIGHT; y++) {\n"
        "    for (int x = 0; x < DISPLAY_WIDTH; x++) {\n"
        "      const uint8_t pair = levels[y * (DISPLAY_WIDTH / 2) + x / 2];\n"
        "      const uint8_t ink = (x & 1) ? (pair & 0x0F) : (pair >> 4);\n"
        "      const uint8_t level = inverted ? ink : 15 - ink;\n"
        "      pixelBuf[y * DISPLAY_WIDTH + x] = argbGray(level * 17);\n"
        "    }\n"
        "  }\n"
        "  pendingPresent.store(true);\n"
        "  return true;\n"
        "}\n\n"
        "void HalDisplay::waitRefreshComplete() {}\n", 1))

    # 19. Internal memory the Wi-Fi driver holds while it is on (ORBITINK_SIM_WIFI_HEAP bytes,
    #     none by default), so a scenario can run short of it once connected.
    if patch(src / "WiFi.h", "ORBITINK_SIM_WIFI_HEAP", lambda t: t.replace(
            '#include "WString.h"\n',
            '#include "WString.h"\n#include "esp_heap_caps.h"\n', 1).replace(
            "  bool mode(wifi_mode_t mode) {\n    currentMode = mode;\n",
            "  void *driverHeap = nullptr;\n"
            "  bool mode(wifi_mode_t mode) {\n    currentMode = mode;\n"
            "    if (mode == WIFI_OFF) {\n"
            "      if (driverHeap) heap_caps_free(driverHeap);\n"
            "      driverHeap = nullptr;\n"
            "    } else if (const char *held = std::getenv(\"ORBITINK_SIM_WIFI_HEAP\"); held && !driverHeap) {\n"
            "      driverHeap = heap_caps_malloc(std::strtoul(held, nullptr, 10), MALLOC_CAP_INTERNAL);\n"
            "    }\n", 1)):
        changed.append("Wi-Fi driver memory (ORBITINK_SIM_WIFI_HEAP)")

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
