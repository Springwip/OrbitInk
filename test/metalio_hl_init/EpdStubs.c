// The display side of EPDiy that highlevel.c calls, on the host: a 4 x 4 panel, and an
// allocator that can refuse its Nth allocation.
#include <stdlib.h>

#include "epdiy.h"

int hl_fail_allocation = 0;  // 1-based allocation to refuse, 0 = none
int hl_allocations = 0;
int hl_live = 0;

static void* counted(void* p) {
  if (p != NULL) hl_live++;
  return p;
}

void* heap_caps_aligned_alloc(size_t alignment, size_t size, unsigned caps) {
  (void)alignment;
  (void)caps;
  if (++hl_allocations == hl_fail_allocation) return NULL;
  return counted(malloc(size));
}

void heap_caps_free(void* ptr) {
  if (ptr != NULL) hl_live--;
  free(ptr);
}

size_t heap_caps_get_free_size(unsigned caps) {
  (void)caps;
  return 0;
}

// highlevel.c's dirty_lines buffer comes from malloc(): route it through the same counter.
void* hl_malloc(size_t size) {
  if (++hl_allocations == hl_fail_allocation) return NULL;
  return counted(malloc(size));
}
void hl_free(void* ptr) {
  if (ptr != NULL) hl_live--;
  free(ptr);
}

static const EpdDisplay_t display = {0};
const EpdDisplay_t* epd_get_display() { return &display; }
int epd_width() { return 4; }
int epd_height() { return 4; }
enum EpdRotation epd_get_rotation() { return EPD_ROT_LANDSCAPE; }
void epd_clear() {}
EpdRect epd_full_screen() {
  EpdRect r = {0, 0, 4, 4};
  return r;
}
enum EpdDrawError epd_draw_base(EpdRect area, const uint8_t* data, EpdRect crop_to, enum EpdDrawMode mode,
                                int temperature, const bool* drawn_lines, const uint8_t* drawn_columns,
                                const EpdWaveform* waveform, const EpdRect* scan_window) {
  (void)area, (void)data, (void)crop_to, (void)mode, (void)temperature, (void)drawn_lines, (void)drawn_columns,
      (void)waveform, (void)scan_window;
  return EPD_DRAW_SUCCESS;
}
EpdRect epd_difference_image_cropped(const uint8_t* to, const uint8_t* from, EpdRect crop_to, uint8_t* interlaced,
                                     bool* dirty_lines, uint8_t* col_dirtiness) {
  (void)to, (void)from, (void)interlaced, (void)dirty_lines, (void)col_dirtiness;
  return crop_to;
}
void epd_leading_skip_discard(void) {}
