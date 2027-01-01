#!/usr/bin/env python3
"""requestUpdateAndWait() must wait for a frame that started after the request."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/activities/ActivityManager.cpp").read_text()


def function(signature: str) -> str:
    start = SOURCE.index(signature)
    return SOURCE[start : SOURCE.index("\n}\n", start) + 3]


PROGRAM = r"""
#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#define DEFERRED_GREYS 0
#define ORBITINK_PERF_TRACE 0
#define LOG_ERR(...) (void)0
#define pdTRUE 1
#define portMAX_DELAY 0
#define taskENTER_CRITICAL(m) (m)->lock()
#define taskEXIT_CRITICAL(m) (m)->unlock()

struct Task {
  std::mutex m;
  std::condition_variable cv;
  uint32_t value = 0;
};
using TaskHandle_t = Task*;
thread_local Task* self = nullptr;
enum { eIncrement };
struct Stop {};
std::atomic<bool> stopping{false};
void xTaskNotify(Task* task, int, int) {
  std::lock_guard<std::mutex> g(task->m);
  ++task->value;
  task->cv.notify_all();
}
uint32_t ulTaskNotifyTake(int, int) {
  std::unique_lock<std::mutex> g(self->m);
  self->cv.wait(g, [] { return self->value || stopping; });
  if (!self->value) throw Stop{};
  const uint32_t value = self->value;
  self->value = 0;
  return value;
}
TaskHandle_t xTaskGetCurrentTaskHandle() { return self; }

std::mutex mutex_;
std::atomic<Task*> holder{nullptr};
Task* xSemaphoreGetMutexHolder(int) { return holder; }
std::atomic<int> lockWaiters{0};
struct RenderLock {
  bool owned = true;
  RenderLock() {
    ++lockWaiters;
    mutex_.lock();
    --lockWaiters;
    holder = self;
  }
  RenderLock(RenderLock&& other) : owned(other.owned) { other.owned = false; }
  ~RenderLock() { unlock(); }
  void unlock() {
    if (!owned) return;
    owned = false;
    holder = nullptr;
    mutex_.unlock();
  }
};
struct TouchRegistry {
  static TouchRegistry& getInstance() { static TouchRegistry r; return r; }
  void setEnabled(bool) {}
  void beginFrame() {}
  // The lock is free here: the waiting task gets in before the render task looks for it.
  void endFrame() { std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
};
struct HalPowerManager { struct Lock { Lock() {} ~Lock() {} }; };
struct { bool screenInverted = false; } SETTINGS;
struct { void setInverted(bool) {} } display;
struct { bool hasTouch() { return true; } void setMenuMode(bool) {} } mappedInput;
struct Trace {
  static bool active() { return false; }
  static void frameStarting() {}
  static void frame(const char*) {}
};
namespace trace {
enum class Phase { Render };
struct Span { explicit Span(Phase) {} ~Span() {} };
}

std::atomic<int> state{0}, drawn{-1}, frames{0};
std::atomic<bool> drawing{false}, release{true};
struct Activity {
  std::string name = "Test";
  bool usesMenuButtonOrientation() { return false; }
  bool renderBackdropForOverlay(RenderLock&) { return false; }
  void render(RenderLock&& lock) {
    const int seen = state;
    drawing = true;
    while (!release) std::this_thread::yield();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    drawing = false;
    drawn = seen;
    ++frames;
    lock.unlock();
  }
};
enum class RequestUpdateResult { Rendered, Rejected };
struct ActivityManager {
  std::atomic<bool> framesHeld{false};
  bool enteringActivity = false, entryRenderRequested = false, backdropRenderRequested = false;
  bool restoredActivityNeedsRender = false;
  std::atomic<bool> requestedUpdate{false};
  int renderingMutex = 0;
  std::mutex renderStateMux;
  Task* waitingTaskHandle = nullptr;
  Task* renderTaskHandle = nullptr;
  std::unique_ptr<Activity> currentActivity = std::make_unique<Activity>();
  void renderTaskLoop();
  RequestUpdateResult requestUpdateAndWait(bool backdropOnly);
  void requestUpdate(bool immediate);
};
@FUNCTIONS@
int main() {
  ActivityManager manager;
  Task render, caller;
  self = &caller;
  manager.renderTaskHandle = &render;
  std::thread thread([&] {
    self = &render;
    try { manager.renderTaskLoop(); } catch (const Stop&) {}
  });
  int result = 0;
  // A frame of the old state is being drawn when the new state asks for its own.
  release = false;
  xTaskNotify(&render, 1, eIncrement);
  while (!drawing) std::this_thread::yield();
  state = 1;
  std::thread opener([] {
    while (!lockWaiters) std::this_thread::yield();
    release = true;
  });
  if (manager.requestUpdateAndWait(false) != RequestUpdateResult::Rendered || drawn != 1) {
    std::puts("the frame drawn before the request answered it");
    result = 1;
  }
  opener.join();
  // With nothing being drawn, one request is one frame.
  if (!result) {
    const int before = frames;
    state = 2;
    if (manager.requestUpdateAndWait(true) != RequestUpdateResult::Rendered || drawn != 2 || frames != before + 1) {
      std::puts("a plain request went wrong");
      result = 1;
    }
    RenderLock lock;
    if (manager.requestUpdateAndWait(false) != RequestUpdateResult::Rejected) result = 1;
  }
  // A screen rewrites what it draws: a frame asked for earlier waits, an explicit one does not.
  if (!result) {
    const int before = frames;
    manager.framesHeld = true;
    xTaskNotify(&render, 1, eIncrement);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const bool held = frames == before && manager.requestedUpdate;
    manager.requestUpdate(true);
    while (frames == before && held) std::this_thread::yield();
    if (!held) {
      std::puts("a frame was drawn from data being rewritten");
      result = 1;
    }
  }
  stopping = true;
  { std::lock_guard<std::mutex> g(render.m); render.cv.notify_all(); }
  thread.join();
  return result;
}
"""

functions = function("void ActivityManager::renderTaskLoop() {") + function(
    "RequestUpdateResult ActivityManager::requestUpdateAndWait(const bool backdropOnly) {"
) + function("void ActivityManager::requestUpdate(bool immediate) {")
assert re.search(r"currentActivity->render\(std::move\(lock\)\)", functions)
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "test.cpp"
    source.write_text(PROGRAM.replace("@FUNCTIONS@", functions))
    binary = Path(directory) / "test"
    subprocess.run(["c++", "-std=c++20", "-O1", "-pthread", str(source), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=60)
print("PASS")
