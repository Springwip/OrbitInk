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
    #    -DSIMULATOR_DISPLAY_WIDTH/HEIGHT. The package's own Metalio profile
    #    (d32dbe7, SIMULATOR_DEVICE_METALIO_EINK4_PLUS) is not used: OrbitInk's 4 Plus
    #    simulator keeps the A4 profile (Back, Left and Right keys, Home key) on the
    #    4 Plus panel. The frame buffer offsets are already size_t upstream (d32dbe7).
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
    if patch(src / "BoardConfig.h", "SIMULATOR_DEVICE_EEGO_A4", lambda t: replace_all(t, (
            ("#if defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n#define FREEINK_DEVICE_X4 0",
             "#if defined(SIMULATOR_DEVICE_EEGO_A4)\n"
             "#define FREEINK_DEVICE_X4 0\n#define FREEINK_DEVICE_X3 0\n"
             "#define FREEINK_DEVICE_X4PRO 0\n#define FREEINK_DEVICE_X4CLASSIC 0\n"
             "#define FREEINK_DEVICE_STICKY 0\n#define FREEINK_DEVICE_EEGO_A4 1\n"
             "#elif defined(SIMULATOR_DEVICE_METALIO_EINK4_PLUS)\n#define FREEINK_DEVICE_X4 0"),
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
