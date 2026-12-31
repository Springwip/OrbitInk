// The panel under EPDiy, on the host: each frame drives every pixel with the pushes of the real
// waveform table, and the test reads what is left on the glass.
#include "Glass.h"

#include <BoardConfig.h>
#include <MetalioPlusEpdBoard.h>
#include <PanelDriver.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

extern "C" {
#include <epd_display.h>
#include <epd_highlevel.h>
#include <epdiy.h>
}

Glass glass;

namespace {
constexpr int W = BoardConfig::ACTIVE.displayWidth, H = BoardConfig::ACTIVE.displayHeight;
const EpdDisplay_t panel = {};
const EpdBoardDefinition board = {};
bool timerArmed = false;
void (*timerCallback)(void*) = nullptr;

const EpdWaveformPhases* phasesOf(const EpdWaveform* waveform, const int mode) {
  for (int i = 0; i < waveform->num_modes; ++i)
    if (waveform->mode_data[i]->type == mode) return waveform->mode_data[i]->range_data[0];
  return nullptr;
}
}  // namespace

bool Glass::fireTimer() {
  if (!timerArmed) return false;
  timerArmed = false;
  timerCallback(nullptr);
  return true;
}

extern "C" {
const EpdWaveform epdiy_NULL = {};
const EpdDisplay_t E0470A14_AF = {};
int64_t esp_timer_get_time(void) { return 0; }
esp_err_t esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* out) {
  timerCallback = args->callback;
  *out = reinterpret_cast<esp_timer_handle_t>(&timerArmed);
  return 0;
}
esp_err_t esp_timer_start_once(esp_timer_handle_t, uint64_t) {
  timerArmed = true;
  return 0;
}
esp_err_t esp_timer_stop(esp_timer_handle_t) {
  timerArmed = false;
  return 0;
}
void* heap_caps_malloc(size_t size, unsigned) { return glass.outOfMemory ? nullptr : std::malloc(size); }
void* heap_caps_calloc(size_t count, size_t size, unsigned) {
  return glass.outOfMemory ? nullptr : std::calloc(count, size);
}
void* heap_caps_aligned_alloc(size_t, size_t size, unsigned caps) { return heap_caps_malloc(size, caps); }
void heap_caps_free(void* ptr) { std::free(ptr); }
size_t heap_caps_get_free_size(unsigned) { return 0; }

void epd_init(const EpdBoardDefinition*, const EpdDisplay_t*, enum EpdInitOptions) {}
const EpdDisplay_t* epd_get_display() { return &panel; }
int epd_width() { return W; }
int epd_height() { return H; }
enum EpdRotation epd_get_rotation() { return EPD_ROT_LANDSCAPE; }
void epd_set_rotation(enum EpdRotation) {}
void epd_set_vcom(uint16_t) {}
float epd_ambient_temperature() { return 25; }
void epd_poweron() { glass.powered = !glass.supplyFails; }
void epd_poweroff() {
  ++glass.powerOffs;
  if (glass.powerOffFailures > 0) {
    --glass.powerOffFailures;
    glass.linesWritten = false;
    return;
  }
  glass.linesWritten = true;
  glass.powered = false;
}
void epd_clear() {}
enum EpdDrawError epd_clear_once_checked() { return EPD_DRAW_SUCCESS; }
void epd_set_leading_skip(bool) {}
int epd_last_leading_skip(void) { return 0; }
int epd_last_trailing_skip(void) { return 0; }
void epd_leading_skip_discard(void) {}
EpdRect epd_full_screen() { return {0, 0, W, H}; }

EpdRect epd_difference_image_cropped(const uint8_t* to, const uint8_t* from, EpdRect, uint8_t* interlaced, bool*,
                                     uint8_t*) {
  bool any = false;
  for (int i = 0; i < W * H; ++i) {
    const int shift = i % 2 ? 4 : 0;
    const uint8_t t = to[i / 2] >> shift & 15, f = from[i / 2] >> shift & 15;
    interlaced[i] = static_cast<uint8_t>(t << 4 | f);
    any = any || t != f;
  }
  return any ? epd_full_screen() : EpdRect{0, 0, 0, 0};
}

enum EpdDrawError epd_draw_base(EpdRect, const uint8_t* difference, EpdRect, enum EpdDrawMode mode, int, const bool*,
                                const uint8_t*, const EpdWaveform* waveform, const EpdRect*) {
  ++glass.frames;
  const EpdWaveformPhases* table = phasesOf(waveform, mode & 0x3F);
  if (!table) return EPD_DRAW_MODE_NOT_FOUND;
  const bool cut = glass.cutFrames > 0;
  if (cut) --glass.cutFrames;
  const int phases = cut ? table->phases / 3 : table->phases;
  for (int i = 0; i < W * H; ++i) {
    const int to = difference[i] >> 4, from = difference[i] & 15;
    if ((mode & MODE_SKIP_UNCHANGED) && to == from) continue;
    for (int phase = 0; phase < phases; ++phase) {
      const uint8_t push = table->luts[(phase * 16 + to) * 4 + from / 4] >> (6 - 2 * (from % 4)) & 3;
      if (push == 1) glass.ink[i] = std::min(glass.ink[i] + 1, Glass::BLACK);
      if (push == 2) glass.ink[i] = std::max(glass.ink[i] - 1, 0);
    }
  }
  glass.phases += phases;
  return cut ? EPD_DRAW_EMPTY_LINE_QUEUE : EPD_DRAW_SUCCESS;
}
}

// The driver never touches the shared SPI bus.
namespace freeink {
EpdBus::~EpdBus() = default;
}  // namespace freeink

namespace freeink::metalioplus {
const EpdBoardDefinition& epdBoard() { return board; }
bool panelPowerGood() { return glass.powered; }
bool panelPowerLinesWritten() { return glass.linesWritten; }
}  // namespace freeink::metalioplus
