#pragma once

#include <cstdint>
#include <string>
#include <utility>

// 3 and 4 were the book lists a KOReader sync returned to (before 2.1.0): never reuse them.
enum class PendingOverlayOrigin : uint8_t { None = 0, Reader, Home };
enum class PendingOverlayType : uint8_t { None = 0, ReaderDrawer, FrontlightDrawer };

struct PendingOverlayResume {
  PendingOverlayOrigin origin = PendingOverlayOrigin::None;
  PendingOverlayType overlay = PendingOverlayType::None;
  uint8_t tab = 0;
  uint8_t pane = 0;
  int32_t selectedIndex = 0;
  int32_t scrollPosition = 0;
  std::string bookPath;
  // A book can override global orientation. Preserve that layout while a
  // reader-originated sync restarts through the network boot flow.
  uint8_t readerOrientation = 0;
  bool preserveReaderOrientation = false;

  bool valid() const {
    return (origin == PendingOverlayOrigin::Reader || origin == PendingOverlayOrigin::Home) &&
           overlay != PendingOverlayType::None;
  }
  void clear() { *this = PendingOverlayResume{}; }
};

inline bool consumePendingOverlayResumeOnce(PendingOverlayResume& stored, PendingOverlayResume& value) {
  if (!stored.valid()) return false;
  value = std::move(stored);
  stored.clear();
  return true;
}
