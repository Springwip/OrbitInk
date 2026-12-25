#!/usr/bin/env python3
"""Execute production confirmation handlers with UI/storage boundary doubles."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]

def function(path, signature):
    source = (root / path).read_text()
    start = source.index(signature)
    return source[start:source.index('\n}', start) + 2]

prefix = r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#define LOG_ERR(...) ((void)0)
struct RenderLock {};
struct ActivityResult { bool isCancelled; };
enum class StrId { STR_CANCEL };
constexpr auto STR_SET_SLEEP_COVER_CONFIRM = "Set sleep cover?";
constexpr auto STR_PIN_PNG_WARNING = "Switch to Page Overlay";
const char* tr(const char* value) { return value; }
struct MappedInputManager {
  enum class Button { Confirm };
  bool pressed = false, released = false;
  int held = 0;
  bool isPressed(Button) const { return pressed; }
  bool wasReleased(Button) const { return released; }
  int getHeldTime() const { return held; }
};
struct ConfirmationActivity {
  bool ignoreRelease;
  std::string body;
  ConfirmationActivity(int&, MappedInputManager&, const std::string&, const std::string& text, bool ignore = false)
    : ignoreRelease(ignore), body(text) {}
  void setOptionLabels(StrId, StrId) {}
};
bool failAllocation = false;
template<class T, class... Args> auto makeUniqueNoThrow(Args&&... args) {
  return failAllocation ? std::unique_ptr<T>{} : std::make_unique<T>(std::forward<Args>(args)...);
}
struct CrossPointSettings { enum { OVERLAY = 6, COVER_OVERLAY = 12 }; int sleepScreen = 3; } SETTINGS;
namespace FsHelpers { bool hasPngExtension(const std::string& name) { return name.ends_with(".png"); } }
std::string imageDisplayName(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }
struct BmpViewerActivity {
  int renderer = 0, saves = 0, redraws = 0;
  MappedInputManager mappedInput;
  std::string filePath = "/sleep.png";
  std::atomic<bool> needsImageRedraw{false};
  std::unique_ptr<ConfirmationActivity> confirmation;
  std::function<void(const ActivityResult&)> callback;
  void startActivityForResult(std::unique_ptr<ConfirmationActivity> value, std::function<void(const ActivityResult&)> done) {
    confirmation = std::move(value); callback = std::move(done);
  }
  void doSetSleepCover() { ++saves; }
  void requestImageRedraw() { ++redraws; }
  void confirmSetSleepCover();
};
'''
main = r'''
int main() {
  BmpViewerActivity image;
  image.confirmSetSleepCover();
  assert(image.saves == 0 && image.confirmation->body.find("Switch") != std::string::npos);
  image.callback({true});
  assert(image.saves == 0 && image.redraws == 1);
  image.confirmSetSleepCover();
  image.callback({false});
  assert(image.saves == 1);
  SETTINGS.sleepScreen = CrossPointSettings::COVER_OVERLAY;
  image.confirmSetSleepCover();
  assert(image.confirmation->body == "sleep.png");
  std::puts("Image confirmation and cancellation passed");
}
'''
code = prefix + function('src/activities/util/BmpViewerActivity.cpp', 'void BmpViewerActivity::confirmSetSleepCover(') + main
with tempfile.TemporaryDirectory(prefix='crossink-confirmations-') as temp:
    source, binary = Path(temp) / 'test.cpp', Path(temp) / 'test'
    source.write_text(code)
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++20', '-fsanitize=address,undefined',
                    str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
