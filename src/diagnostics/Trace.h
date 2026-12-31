#pragma once

#include <cstdint>

// OrbitInk Diagnostics detailed trace: what the reader did after each touch or button, and
// where the time went until the panel showed the result.
//
// Off by default (Settings > System > Diagnostics > Detailed trace). While on, one line per
// event goes to /.orbitink/diagnostics/trace.log (lib/Diagnostics/TraceLog.h, two 512 KB
// files) and to the USB serial port:
//   input   a touch (screen coordinates, tap, swipe, long press) or a button (its name)
//   screen  an activity or a popup opened or closed (class names only)
//   frame   a render: the time since the last input, split into onEnter, drawing, panel
//           refresh, and of which SD, cover conversion and network, then for a book its index,
//           unpacking, layout and font work (lib/TraceTiming)
// It never records book text, typed text, titles, file names, addresses or credentials:
// only names fixed in the firmware, coordinates and durations.
//
// The trace switches itself off after the chosen duration of awake time (30 minutes by
// default), so it cannot stay on by mistake; the time left carries across sleep and restarts
// and a cold start begins a new period.
namespace Trace {

// Durations offered in Settings, in minutes; SETTINGS.diagTraceMinutes indexes this.
inline constexpr uint16_t DURATION_MINUTES[] = {15, 30, 60, 120};
inline constexpr uint8_t DURATION_COUNT = sizeof(DURATION_MINUTES) / sizeof(DURATION_MINUTES[0]);
inline constexpr uint8_t DEFAULT_DURATION_INDEX = 1;

// Main task. Starts or stops the trace to match SETTINGS (boot, Settings, web portal).
void applySettings();
// Main loop: writes pending lines, and turns the trace off once its time is up.
void service();
// Before deep sleep or a restart: writes pending lines and keeps the time left.
void beforeSleep();

bool active();
// Seconds of trace left (0 when off).
uint32_t remainingSeconds();

// Any task. Cheap when the trace is off (one atomic load).
void tap(int x, int y);
void touchDown(int x, int y);
void longPress(int x, int y);
void swipe(int x0, int y0, int x1, int y1);
void button(const char* name, bool pressed);
void screen(const char* name, bool opened);
// Main task, on every screen change: while a text entry screen is in front, inputs and
// frames are not written (a key's coordinates or timing would give away what is typed);
// one "input masked" line marks the start and "input unmasked" the end.
void setInputMasked(bool masked);
// Render task, around each render: frameStarting() before it, frame() after it. frame()
// writes one line with the breakdown of the time since the last input; an input that came
// while the render was running is reported by the next frame, which is the one showing it.
void frameStarting();
void frame(const char* name);

#ifdef SIMULATOR
// Smoke tests: pretends `seconds` of awake time went by (auto switch-off check).
void simulatorAdvance(uint32_t seconds);
#endif

}  // namespace Trace
