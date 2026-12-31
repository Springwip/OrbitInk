#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "AppCapabilities.h"
#include "components/themes/BaseTheme.h"

class TouchRegistry {
 public:
  enum Kind : uint8_t { Item = 0, Back = 1, Tab = 2, Cover = 3, Button = 4 };

  static TouchRegistry& getInstance();

  void setEnabled(bool enabled) { enabled_ = enabled; }
  bool isEnabled() const { return enabled_; }

  void beginFrame();
  void add(const Rect& rect, int id, Kind kind);
  // The frame leaves for the panel: its targets answer while the image forms. Nothing outside a
  // frame. Targets added later in the same frame wait for endFrame().
  void publish();
  void endFrame();
  void clear();
  // False between two screens: clear() was called and no frame has left since.
  bool isPublished() const;
  bool hitTest(int x, int y, Kind kind, int& outId) const;

 private:
  static constexpr size_t CAPACITY = 64;

  struct Target {
    Target() : rect(0, 0, 0, 0), id(-1), kind(Item) {}
    Target(const Rect& rect, int16_t id, uint8_t kind) : rect(rect), id(id), kind(kind) {}

    Rect rect;
    int16_t id;
    uint8_t kind;
  };

  struct Targets {
    std::array<Target, CAPACITY> items{};
    size_t count = 0;
  };

  mutable std::mutex mutex_;  // the render task composes, the main task reads
  Targets composed_;
  Targets live_;
  bool composing_ = false;
  bool published_ = true;
  bool enabled_ = false;
};
