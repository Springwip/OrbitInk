#pragma once
#include <cstdint>
// The persisted trigger values of src/QuickActions.h (kept stable there).
namespace QuickActions {
enum class Trigger : uint8_t {
  None = 0,
  ShortPower,
  LongPower,
  LongBack,
  LongMenu,
  PowerUp,
  TapHome,
  LongPressHome,
  DoubleTapHome,
  UpDown,
  SideUpShort,
  SideUpLong,
  SideDownShort,
  SideDownLong,
  FrontLeftLong,
  FrontRightLong,
};
}  // namespace QuickActions
