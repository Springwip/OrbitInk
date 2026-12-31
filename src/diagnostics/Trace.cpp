#include "Trace.h"

#include <Arduino.h>
#include <Logging.h>
#include <TraceLog.h>
#include <TraceTiming.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "CrossPointSettings.h"

namespace Trace {
namespace {

constexpr uint32_t RTC_MAGIC = 0x54524345;  // "TRCE"
// Time left of a running trace, kept across deep sleep and software restarts. RTC memory
// is not cleared on those, and the magic tells a real value from a cold start's garbage.
#ifndef SIMULATOR
RTC_NOINIT_ATTR
#endif
uint32_t rtcMagic;
#ifndef SIMULATOR
RTC_NOINIT_ATTR
#endif
uint32_t rtcRemainingS;

bool running = false;  // main task only
unsigned long startedAtMs = 0;
uint32_t periodS = 0;  // length of the current period
uint8_t periodIndex = DEFAULT_DURATION_INDEX;

// Last input, read by frame() on the render task.
std::mutex inputMutex;
unsigned long inputAtMs = 0;
bool inputPending = false;
char inputLabel[24] = "";
// A render in progress, and when it started. An input that arrives during it is shown by the
// NEXT frame: this one was drawn before the input (beta.3 A4 report P1, where a second tap
// read as a feedback refresh of ~500 ms with no drawing).
bool rendering = false;
unsigned long renderStartedAtMs = 0;
// Text entry in front (setInputMasked): no input or frame lines.
std::atomic<bool> inputMasked{false};

uint8_t durationIndex() {
  return SETTINGS.diagTraceMinutes < DURATION_COUNT ? SETTINGS.diagTraceMinutes : DEFAULT_DURATION_INDEX;
}

uint32_t elapsedS() { return static_cast<uint32_t>((millis() - startedAtMs) / 1000UL); }

void emit(const char* format, ...) {
  char text[224];
  va_list args;
  va_start(args, format);
  const int length = vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  if (length < 0) return;
  logPrintf("INF", "TRC", "%s\n", text);
  char line[240];
  const int lineLength = snprintf(line, sizeof(line), "[%lu] %s\n", static_cast<unsigned long>(millis()), text);
  if (lineLength > 0) {
    TraceLog::push(line,
                   static_cast<size_t>(lineLength) < sizeof(line) ? static_cast<size_t>(lineLength) : sizeof(line) - 1);
  }
}

void markInput(const char* label) {
  std::lock_guard<std::mutex> lock(inputMutex);
  if (!rendering) {
    // The breakdown starts at this input. During a render it starts with the next frame.
    uint32_t discard[trace::PHASE_COUNT];
    trace::takeTotals(discard);
  }
  inputAtMs = millis();
  inputPending = true;
  snprintf(inputLabel, sizeof(inputLabel), "%s", label);
}

void start(const uint32_t seconds) {
  if (!TraceLog::start()) {
    SETTINGS.diagTrace = 0;
    return;
  }
  periodIndex = durationIndex();
  periodS = seconds;
  startedAtMs = millis();
  running = true;
  trace::setEnabled(true);
  emit("trace on for %lu min", static_cast<unsigned long>((seconds + 59) / 60));
}

void stop(const char* reason) {
  if (!running) return;
  emit("trace off (%s)", reason);
  trace::setEnabled(false);
  running = false;
  rtcMagic = 0;
  TraceLog::stop();
}

}  // namespace

void applySettings() {
  const bool wanted = SETTINGS.diagTrace != 0;
  if (!wanted) {
    stop("turned off");
    rtcMagic = 0;
    return;
  }
  const uint32_t fullS = static_cast<uint32_t>(DURATION_MINUTES[durationIndex()]) * 60u;
  if (running) {
    // A new duration chosen while tracing starts a new period of that length.
    if (durationIndex() != periodIndex) {
      periodIndex = durationIndex();
      periodS = fullS;
      startedAtMs = millis();
      emit("trace period now %u min", static_cast<unsigned>(DURATION_MINUTES[periodIndex]));
    }
    return;
  }
  // Resuming after a sleep or a restart keeps the time left; a cold start gets a new period.
  const bool resume = rtcMagic == RTC_MAGIC && rtcRemainingS > 0 && rtcRemainingS <= fullS;
  start(resume ? rtcRemainingS : fullS);
  rtcMagic = 0;
}

void service() {
  if (!running) return;
  TraceLog::service();
  if (elapsedS() < periodS) return;
  stop("time is up");
  SETTINGS.diagTrace = 0;
  if (!SETTINGS.saveToFile()) LOG_ERR("TRC", "Could not save the trace switch-off");
}

void beforeSleep() {
  if (!running) return;
  const uint32_t used = elapsedS();
  rtcRemainingS = used < periodS ? periodS - used : 0;
  rtcMagic = RTC_MAGIC;
  emit("sleep, %lu s of trace left", static_cast<unsigned long>(rtcRemainingS));
  TraceLog::flush();
}

bool active() { return trace::enabled(); }

uint32_t remainingSeconds() {
  if (!running) return 0;
  const uint32_t used = elapsedS();
  return used < periodS ? periodS - used : 0;
}

void tap(const int x, const int y) {
  if (!trace::enabled() || inputMasked.load(std::memory_order_relaxed)) return;
  markInput("tap");
  emit("input tap %d,%d", x, y);
}

void touchDown(const int x, const int y) {
  if (!trace::enabled() || inputMasked.load(std::memory_order_relaxed)) return;
  emit("input touch %d,%d", x, y);
}

void longPress(const int x, const int y) {
  if (!trace::enabled() || inputMasked.load(std::memory_order_relaxed)) return;
  markInput("long press");
  emit("input long press %d,%d", x, y);
}

void swipe(const int x0, const int y0, const int x1, const int y1) {
  if (!trace::enabled() || inputMasked.load(std::memory_order_relaxed)) return;
  markInput("swipe");
  emit("input swipe %d,%d -> %d,%d", x0, y0, x1, y1);
}

void button(const char* name, const bool pressed) {
  if (!trace::enabled() || inputMasked.load(std::memory_order_relaxed)) return;
  if (pressed) {
    char label[24];
    snprintf(label, sizeof(label), "%s", name);
    markInput(label);
  }
  emit("input %s %s", name, pressed ? "press" : "release");
}

void screen(const char* name, const bool opened) {
  if (!trace::enabled()) return;
  emit("screen %s %s", opened ? "open" : "close", name);
}

void setInputMasked(const bool masked) {
  if (inputMasked.exchange(masked) == masked || !trace::enabled()) return;
  if (masked) {
    std::lock_guard<std::mutex> lock(inputMutex);
    inputPending = false;
  }
  emit(masked ? "input masked (text entry)" : "input unmasked");
}

void frameStarting() {
  if (!trace::enabled()) return;
  std::lock_guard<std::mutex> lock(inputMutex);
  rendering = true;
  renderStartedAtMs = millis();
}

void frame(const char* name) {
  bool inputDuringRender = false;
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    inputDuringRender = rendering && static_cast<long>(inputAtMs - renderStartedAtMs) > 0;
    rendering = false;
  }
  if (!trace::enabled()) return;
  uint32_t ms[trace::PHASE_COUNT];
  trace::takeTotals(ms);
  if (inputMasked.load(std::memory_order_relaxed)) return;  // one frame per key would count them
  const auto at = [&ms](const trace::Phase phase) {
    return static_cast<unsigned long>(ms[static_cast<size_t>(phase)]);
  };
  // render() includes the refreshes it waits for: drawing is what is left.
  const unsigned long refresh = at(trace::Phase::Refresh);
  const unsigned long render = at(trace::Phase::Render);
  const unsigned long draw = render > refresh ? render - refresh : 0;
  char after[48] = "";
  {
    std::lock_guard<std::mutex> lock(inputMutex);
    if (inputPending && !inputDuringRender) {
      snprintf(after, sizeof(after), " %lu ms after %s", static_cast<unsigned long>(millis() - inputAtMs), inputLabel);
      inputPending = false;
    }
  }
  // Opening a book or a chapter: left out of the other frames.
  char reading[72] = "";
  const unsigned long book = at(trace::Phase::Book), unzip = at(trace::Phase::Unzip);
  const unsigned long layout = at(trace::Phase::Layout), font = at(trace::Phase::Font);
  if (book || unzip || layout || font) {
    snprintf(reading, sizeof(reading), " | book=%lu unzip=%lu layout=%lu font=%lu", book, unzip, layout, font);
  }
  emit("frame %s%s: enter=%lu draw=%lu refresh=%lu | sd=%lu cover=%lu net=%lu%s", name, after, at(trace::Phase::Enter),
       draw, refresh, at(trace::Phase::Sd), at(trace::Phase::Cover), at(trace::Phase::Network), reading);
}

#ifdef SIMULATOR
void simulatorAdvance(const uint32_t seconds) { startedAtMs -= static_cast<unsigned long>(seconds) * 1000UL; }
#endif

}  // namespace Trace
