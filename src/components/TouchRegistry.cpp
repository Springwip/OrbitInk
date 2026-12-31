#include "TouchRegistry.h"

#include <Logging.h>

namespace {
bool contains(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}
}  // namespace

TouchRegistry& TouchRegistry::getInstance() {
  static TouchRegistry instance;
  return instance;
}

void TouchRegistry::beginFrame() {
  if (!enabled_) return;
  const std::lock_guard guard(mutex_);
  composed_.count = 0;
  composing_ = true;
}

void TouchRegistry::add(const Rect& rect, const int id, const Kind kind) {
  if (!enabled_) return;
  {
    const std::lock_guard guard(mutex_);
    if (composed_.count < CAPACITY) {
      composed_.items[composed_.count++] = Target{rect, static_cast<int16_t>(id), static_cast<uint8_t>(kind)};
      return;
    }
  }
  LOG_ERR("TOUCH", "no room for a touch target (%u)", static_cast<unsigned>(CAPACITY));
}

void TouchRegistry::publish() {
  if (!enabled_) return;
  const std::lock_guard guard(mutex_);
  if (!composing_) return;
  live_ = composed_;
  published_ = true;
}

void TouchRegistry::endFrame() {
  publish();
  const std::lock_guard guard(mutex_);
  composing_ = false;
}

void TouchRegistry::clear() {
  const std::lock_guard guard(mutex_);
  // A frame of the screen that goes away may still be composed: its targets go with it.
  composed_.count = live_.count = 0;
  composing_ = published_ = false;
}

bool TouchRegistry::isPublished() const {
  const std::lock_guard guard(mutex_);
  return published_;
}

bool TouchRegistry::hitTest(const int x, const int y, const Kind kind, int& outId) const {
  if (!enabled_) return false;
  const std::lock_guard guard(mutex_);
  for (size_t i = live_.count; i-- > 0;) {
    const Target& target = live_.items[i];
    if (target.kind == kind && contains(target.rect, x, y)) {
      outId = target.id;
      return true;
    }
  }
  return false;
}
