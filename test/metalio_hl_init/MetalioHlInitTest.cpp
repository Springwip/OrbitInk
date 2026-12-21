// The Metalio display's EPDiy state (highlevel.c of the SDK's EPDiy, with SDK patch 0011): five buffers, four
// of them in PSRAM. A refused allocation must give an empty state with nothing left
// allocated, never a half-built one, whether or not assertions are compiled in.

#include <gtest/gtest.h>

extern "C" {
#include "epd_highlevel.h"
extern int hl_fail_allocation;
extern int hl_allocations;
extern int hl_live;
void heap_caps_free(void* ptr);
void hl_free(void* ptr);
}

TEST(MetalioHlInit, ARefusedAllocationGivesAnEmptyStateAndFreesTheRest) {
  for (int refused = 1; refused <= 5; refused++) {
    SCOPED_TRACE(refused);
    hl_fail_allocation = refused;
    hl_allocations = 0;
    const EpdiyHighlevelState state = epd_hl_init(nullptr);
    EXPECT_EQ(state.front_fb, nullptr);
    EXPECT_EQ(state.back_fb, nullptr);
    EXPECT_EQ(state.difference_fb, nullptr);
    EXPECT_EQ(state.dirty_lines, nullptr);
    EXPECT_EQ(state.dirty_columns, nullptr);
    EXPECT_EQ(hl_live, 0);
    EXPECT_EQ(hl_allocations, 5);
  }

  // A failed init leaves the display uninitialised, so a later one can still succeed.
  hl_fail_allocation = 0;
  const EpdiyHighlevelState state = epd_hl_init(nullptr);
  EXPECT_NE(state.front_fb, nullptr);
  EXPECT_NE(state.back_fb, nullptr);
  EXPECT_NE(state.difference_fb, nullptr);
  EXPECT_NE(state.dirty_lines, nullptr);
  EXPECT_NE(state.dirty_columns, nullptr);
  EXPECT_EQ(hl_live, 5);

  // The firmware keeps this state for its lifetime; the test hands it back so a leak
  // checker (ASan) sees nothing left, and so the count proves every buffer was counted.
  heap_caps_free(state.back_fb);
  heap_caps_free(state.front_fb);
  heap_caps_free(state.difference_fb);
  hl_free(state.dirty_lines);
  heap_caps_free(state.dirty_columns);
  EXPECT_EQ(hl_live, 0);
}
