#pragma once

#include <type_traits>
#include <utility>

class Activity;  // forward declaration

// RAII helper to lock rendering mutex for the duration of a scope.
class RenderLock {
  bool isLocked = false;

 public:
  // IfNotHeld: nothing to take, nor to give back, when the current task already holds it.
  enum class Mode { Blocking, Try, IfNotHeld };
  explicit RenderLock(Mode mode = Mode::Blocking);
  explicit RenderLock(Activity&, Mode mode = Mode::Blocking);  // Compatibility overload used by activity call sites.
  RenderLock(const RenderLock&) = delete;
  RenderLock& operator=(const RenderLock&) = delete;
  ~RenderLock();
  void unlock();
  bool ownsLock() const { return isLocked; }
  static bool peek();
  // For helpers reached both inside a render lock and from main-loop shortcuts.
  static bool heldByCurrentTask();
};

// Keeps frames from starting while a screen rebuilds lists or texts that render() reads, for
// work too long, or too deep in helpers that lock, to hold the lock itself.
class FrameHold {
  bool heldBefore = false;

 public:
  FrameHold();
  FrameHold(const FrameHold&) = delete;
  FrameHold& operator=(const FrameHold&) = delete;
  ~FrameHold();
};

// Replaces something render() reads through a pointer (a text, a list) between two frames:
// the render task may be drawing from it right now.
template <typename T>
void setDrawn(T& field, std::type_identity_t<T> value) {
  const RenderLock lock(RenderLock::Mode::IfNotHeld);
  std::swap(field, value);
}
