#!/usr/bin/env python3
"""A computer polling the USB file transfer keeps the reader awake; silence lets it sleep."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src/network/UsbSerialFileTransfer.cpp").read_text()
handler = source[source.index("ProcessResult handleCommand()"):source.index("ProcessResult handleLine()")]
main = (ROOT / "src/main.cpp").read_text()
idle_start = main.index("  static unsigned long lastActivityTime = millis();")
activity_block = main[idle_start:main.index("  if (userInputReceived) {", idle_start)]
harness = r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "network/UsbSerialFileTransfer.h"
constexpr uint32_t SHORT_TIMEOUT_MS = 1000;
using UsbSerialFileTransfer::ProcessResult;
std::vector<uint8_t> incoming;
size_t offset = 0;
bool fileTransferAllowed = true, statusSent = true;
uint32_t clockMs = 0;
uint32_t millis() { return clockMs; }
struct Manager { bool preventAutoSleep() const { return false; } } activityManager;
struct PowerManager { void setPowerSaving(bool) {} } powerManager;
std::atomic<bool> storageTransitionAborted{false};
bool ensureFileTransferAllowed() { return fileTransferAllowed; }
std::string reply;
bool writeLine(const char* text) { reply = text; return true; }
bool readExact(uint8_t* target, size_t n, uint32_t) {
  if (n > incoming.size() - offset) return false;
  memcpy(target, incoming.data() + offset, n);
  offset += n;
  return true;
}
bool handleStatus() { return statusSent; }
void handleList() {}
void handleMkdir() {}
void handleWrite() {}
void handleRemove() {}
void handleRename() {}
void handleRead() {}
'''
idle = """
bool shouldSleep(ProcessResult usbResult) {
  const bool userInputReceived = false;
""" + activity_block + """
  return millis() - lastActivityTime >= 60000;
}
"""
tests = r'''
ProcessResult command(uint8_t code) {
  incoming = {code};
  offset = 0;
  return handleCommand();
}
int main() {
  assert(!shouldSleep(ProcessResult::None));
  // Polling keeps a reader awake whose one-minute idle timeout would expire mid-run.
  for (unsigned i = 0; i < 204; ++i) {
    clockMs += 450;
    const auto result = command('S');
    assert(result == ProcessResult::HostActivity && !shouldSleep(result));
  }
  assert(clockMs > 60000);
  statusSent = false;
  assert(command('S') == ProcessResult::None);
  statusSent = true;
  fileTransferAllowed = false;
  assert(command('S') == ProcessResult::None);
  fileTransferAllowed = true;
  clockMs += 60000;
  assert(shouldSleep(ProcessResult::None));
  // The book sync command of earlier versions is refused, not left waiting.
  assert(command('P') == ProcessResult::None && reply == "ERR:unknown_cmd\n");
  puts("USB host activity and idle-timeout checks passed");
}
'''
with tempfile.TemporaryDirectory(prefix="orbitink-usb-activity-") as tmp:
    tmp = Path(tmp)
    (tmp / "test.cpp").write_text(harness + handler + idle + tests)
    binary = tmp / "test"
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-Wno-unused-variable",
                    "-fsanitize=address,undefined", "-I" + str(ROOT / "src"), str(tmp / "test.cpp"),
                    "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
