// The Metalio display's EPDiy state (lib/EpdiyMetalio/src/highlevel.c): five buffers, four
// of them in PSRAM. A refused allocation must give an empty state with nothing left
// allocated, never a half-built one, whether or not assertions are compiled in.

#include <gtest/gtest.h>

extern "C" {
#include "epd_highlevel.h"
extern int hl_fail_allocation;
extern int hl_allocations;
extern int hl_live;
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
}
