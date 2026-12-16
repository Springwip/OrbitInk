#pragma once

#ifdef SIMULATOR

#include <FreeInkUI.h>

#include <array>

// Where the last build drew each list or grid row, so simulator smokes can press a row with a
// real finger (CI-39-r) instead of calling the row's handler. Render task writes, the smoke reads
// under RenderLock.
class SimulatorRowRects {
 public:
  void clear() { count = 0; }
  void add(const int row, const freeink::ui::Rect& rect) {
    for (size_t i = 0; i < count; ++i) {
      if (rows[i].row == row) {
        rows[i].rect = rect;
        return;
      }
    }
    if (count < rows.size()) rows[count++] = {row, rect};
  }
  // A uniform list: `drawn` rows of `rowHeight` (plus `rowGap`) from `top`, starting at `area.y`.
  void addList(const freeink::ui::Rect& area, const int top, const int drawn, const int rowHeight, const int rowGap) {
    for (int i = 0; i < drawn; ++i) {
      add(top + i, freeink::ui::Rect{area.x, static_cast<int16_t>(area.y + i * (rowHeight + rowGap)), area.width,
                                     static_cast<int16_t>(rowHeight)});
    }
  }
  bool center(const int row, int& x, int& y) const {
    for (size_t i = 0; i < count; ++i) {
      if (rows[i].row != row) continue;
      x = rows[i].rect.x + rows[i].rect.width / 2;
      y = rows[i].rect.y + rows[i].rect.height / 2;
      return true;
    }
    return false;
  }

 private:
  struct Entry {
    int row;
    freeink::ui::Rect rect;
  };
  std::array<Entry, 40> rows{};
  size_t count = 0;
};

#endif
