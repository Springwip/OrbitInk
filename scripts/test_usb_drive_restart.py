#!/usr/bin/env python3
"""Compile the production restart functions against an ordered USB/reset spy."""

from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


def main():
    source = (ROOT / "src/main.cpp").read_text()
    production = "\n".join(function(source, signature) for signature in (
        "static bool restartWithSilentToken(",
        "static bool silentRestartToHome(",
        "bool silentRestart()",
        "bool restartToHomeAfterStorageHandoff()",
    ))
    harness = r'''
#include <cassert>
#include <cstdint>
#include <optional>
#include <vector>

#include "SilentRestart.h"

enum Event { Popup, Delay, HeldEvents, Flush, Sync, Handoff, Restart };
std::vector<Event> events;
bool deepSleepInProgress = false;
struct Light { bool on = false; bool isOn() const { return on; } } Frontlight;
struct Gui { template <typename R> void drawPopup(R&, int) { events.push_back(Popup); } } GUI;
constexpr int STR_LOADING = 0;
int tr(int value) { return value; }
template <typename... Args> void logStub(Args...) {}
#define LOG_DBG(...) logStub(__VA_ARGS__)
#define LOG_INF(...) logStub(__VA_ARGS__)
struct RenderLock { static bool heldByCurrentTask() { return false; } };
namespace DiagnosticsLog { void flush() { events.push_back(Flush); } }
namespace Diagnostics { void recordRestartMemory() {} void recordCardWrites() {} }
bool heldEventsWritten = true;
int heldEventsDropped = 0;
namespace BookOrbitStatsQueue {
bool flushDeferred() { events.push_back(HeldEvents); return heldEventsWritten; }
void dropDeferred(const char*) { ++heldEventsDropped; }
}
bool storageSyncOk = true, saveAlertQueued = false, libraryFresh = true, scanTokenFresh = false;
bool syncStorageBeforeTransition() { events.push_back(Sync); return storageSyncOk; }
void queueStorageSaveAlert() { saveAlertQueued = true; }
namespace library { bool libraryIndexNeedsRefresh() { return !libraryFresh; } }
struct { void save(bool fresh) { scanTokenFresh = fresh; } } libraryScanSleepToken;
struct { void clearScreen() {} } renderer;
void delay(unsigned) { events.push_back(Delay); }
void handoffUsbOtgToSerialJtag() { events.push_back(Handoff); }
struct Esp { void restart() { events.push_back(Restart); } } ESP;
'''
    checks = r'''
int main() {
  (void)startSilentRestartCount(true);
  for (bool lightOn : {false, true}) {
    armSilentRestartReaderPageBuild("/books/A.epub", 1, 2, false);
    Frontlight.on = lightOn;
    assert(silentRestart());
    assert((events == std::vector<Event>{Popup, Delay, HeldEvents, Flush, Sync, Restart}));
    assert(scanTokenFresh);  // An ordinary restart keeps the Library index.
    events.clear();
    assert(restartToHomeAfterStorageHandoff());
    assert((events == std::vector<Event>{Popup, Delay, HeldEvents, Flush, Sync, Handoff, Restart}));
    assert(!scanTokenFresh);  // The host may have rewritten the card: rescan.
    const SilentRebootToken token = takeSilentRebootToken();
    assert(token.isSilentReboot && token.target == SILENT_REBOOT_TARGET_HOME);
    assert(token.hasRestartFrontlight && token.restartFrontlightOn == lightOn);
    assert(token.payload == 0);
    uint16_t spine = 0, page = 0;
    bool autoTurn = false;
    assert(!consumeSilentRestartReaderPageBuild("/books/A.epub", spine, page, autoTurn));
    events.clear();
  }
  // A failed storage flush must cancel the restart and its token.
  storageSyncOk = false;
  assert(!restartToHomeAfterStorageHandoff());
  assert((events == std::vector<Event>{Popup, Delay, HeldEvents, Flush, Sync}));
  assert(saveAlertQueued && !silentRebootTokenArmed() && !takeSilentRebootToken().hasRestartFrontlight);
  events.clear();
  storageSyncOk = true;
  // Two restarts per loop turn reached ESP.restart(); the cancelled one is not counted.
  assert(startSilentRestartCount(false) == 4);
  // Reading events still held in RAM are written before the storage sync; if the card
  // refuses them they are dropped (counted as lost) rather than kept past the reset.
  assert(heldEventsDropped == 0);
  heldEventsWritten = false;
  assert(silentRestart());
  assert((events == std::vector<Event>{Popup, Delay, HeldEvents, Flush, Sync, Restart}));
  assert(heldEventsDropped == 1);
  events.clear();
  heldEventsWritten = true;
  deepSleepInProgress = true;
  assert(!restartToHomeAfterStorageHandoff());
  assert(events.empty());
}
'''
    with tempfile.TemporaryDirectory(prefix="crossink-usb-restart-") as directory:
        work = Path(directory)
        cpp = work / "restart.cpp"
        cpp.write_text(harness + production + checks)
        program = work / "restart"
        checksums = work / "uzlib_checksums.o"
        subprocess.run(["cc", "-c", str(ROOT / "lib/uzlib/src/uzlib_checksums.c"), "-o", str(checksums)],
                       check=True)
        subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-I", str(ROOT / "src"), "-I", str(ROOT / "lib/uzlib/src"),
                        str(cpp), str(ROOT / "src/SilentRestart.cpp"), str(checksums),
                        "-o", str(program)], check=True)
        subprocess.run([str(program)], check=True)
    print("USB restart order, held reading events, ordinary restart, light-state retention, storage-flush failure and sleep guard passed")


if __name__ == "__main__":
    main()
