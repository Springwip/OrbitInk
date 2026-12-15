#pragma once

// Test stub for src/diagnostics/Trace.h: records the popup open/close lines OptionPopup sends.
namespace Trace {

struct ScreenEvents {
  int opened = 0;
  int closed = 0;
};

inline ScreenEvents& screenEvents() {
  static ScreenEvents events;
  return events;
}

inline void screen(const char*, const bool opened) {
  if (opened) {
    ++screenEvents().opened;
  } else {
    ++screenEvents().closed;
  }
}

}  // namespace Trace
