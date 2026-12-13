#pragma once

#include <HalGPIO.h>

#include "AppCapabilities.h"

// Picco's physical slide switch locks screen input across the whole app.
// Host tests can exercise this policy without enabling Picco hardware drivers.
inline constexpr bool deviceUsesGlobalTouchscreenLock() {
#if defined(SIMULATOR) && defined(CROSSINK_SIMULATOR_GLOBAL_TOUCHSCREEN_LOCK)
  return true;
#else
  return false;
#endif
}

inline bool deviceHasEdgeSideButtons(const HalGPIO& gpio) {
#ifdef SIMULATOR
  (void)gpio;
  return false;
#else
  return gpio.hasEdgeSideButtons();
#endif
}

// Portrait side-button geometry for orientation-aware menu and slider input.
// Keep the legacy side-button hint layout separate.
inline bool deviceUsesHorizontalSideButtonsForMenus(const HalGPIO& gpio) { return deviceHasEdgeSideButtons(gpio); }

inline bool deviceUsesSideButtonHintGutters(const HalGPIO& gpio) {
  if (!deviceHasEdgeSideButtons(gpio)) return false;
  return !gpio.hasTouch();
}

// Touch readers can safely dedicate both side buttons to a chord because Back
// and Confirm remain available on-screen. X4 Classic has the same two edge
// buttons plus a separate four-button front cluster, so it has the same escape
// path without a touchscreen.
inline bool deviceSupportsSideButtonChord(const HalGPIO& gpio) {
#if FREEINK_DEVICE_EEGO_A4
  // EEGO reserves Up + Down for a hardware reset.
  return false;
#else
  return gpio.hasTouch();
#endif
}
