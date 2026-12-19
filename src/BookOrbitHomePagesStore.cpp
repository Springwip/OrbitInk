#include "BookOrbitHomePagesStore.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <iterator>

namespace BookOrbitHomePages {
namespace {
static_assert(static_cast<int>(Layout::Count) <= kFirstCustomLayout, "the custom layouts' numbers stay free");
// Every layout's slots end to end, in Layout order; kLayouts says where each starts.
constexpr Slot kSlots[] = {
    // Home
    {0, 0, 4, 2},
    {0, 2, 2, 1},
    {2, 2, 2, 1},
    {0, 3, 2, 1},
    {2, 3, 2, 1},
    {0, 4, 4, 2},
    // Library
    {0, 0, 4, 2},
    {0, 2, 4, 2},
    {0, 4, 2, 1},
    {2, 4, 2, 1},
    {0, 5, 2, 1},
    {2, 5, 2, 1},
    // Stats
    {0, 0, 4, 2},
    {0, 2, 2, 1},
    {2, 2, 2, 1},
    {0, 3, 2, 1},
    {2, 3, 2, 1},
    {0, 4, 4, 1},
    {0, 5, 4, 1},
    // Reading
    {0, 0, 4, 2},
    {0, 2, 4, 1},
    {0, 3, 4, 2},
    {0, 5, 4, 1},
    // StatsWide
    {0, 0, 4, 2},
    {0, 2, 4, 1},
    {0, 3, 2, 1},
    {2, 3, 2, 1},
    {0, 4, 4, 1},
    {0, 5, 4, 1},
    // Mosaic
    {0, 0, 2, 2},
    {2, 0, 2, 2},
    {0, 2, 2, 2},
    {2, 2, 2, 2},
    {0, 4, 2, 2},
    {2, 4, 2, 2},
    // Dashboard
    {0, 0, 4, 2},
    {0, 2, 1, 1},
    {1, 2, 1, 1},
    {2, 2, 1, 1},
    {3, 2, 1, 1},
    {0, 3, 2, 1},
    {2, 3, 2, 1},
    {0, 4, 4, 2},
    // Magazine
    {0, 0, 4, 2},
    {0, 2, 2, 2},
    {2, 2, 1, 1},
    {3, 2, 1, 1},
    {2, 3, 1, 1},
    {3, 3, 1, 1},
    {0, 4, 1, 1},
    {1, 4, 1, 1},
    {2, 4, 2, 2},
    {0, 5, 1, 1},
    {1, 5, 1, 1},
    // Columns
    {0, 0, 2, 2},
    {2, 0, 2, 1},
    {2, 1, 2, 1},
    {0, 2, 2, 1},
    {2, 2, 2, 2},
    {0, 3, 2, 1},
    {0, 4, 4, 2},
    // Bands
    {0, 0, 4, 1},
    {0, 1, 4, 1},
    {0, 2, 4, 1},
    {0, 3, 4, 1},
    {0, 4, 4, 1},
    {0, 5, 4, 1},
    // Compact
    {0, 0, 4, 1},
    {0, 1, 2, 1},
    {2, 1, 2, 1},
    {0, 2, 1, 1},
    {1, 2, 1, 1},
    {2, 2, 1, 1},
    {3, 2, 1, 1},
    {0, 3, 2, 1},
    {2, 3, 2, 1},
    {0, 4, 1, 1},
    {1, 4, 1, 1},
    {2, 4, 1, 1},
    {3, 4, 1, 1},
    {0, 5, 4, 1},
    // Essentials
    {0, 0, 4, 2},
    {0, 2, 2, 1},
    {2, 2, 2, 1},
    {0, 3, 4, 1},
    {0, 4, 4, 1},
    {0, 5, 4, 1},
    // Focus
    {0, 0, 4, 2},
    {0, 2, 4, 1},
    {0, 3, 4, 2},
    {0, 5, 4, 1},
};

struct LayoutSlots {
  uint8_t first;
  uint8_t count;
};
constexpr LayoutSlots kLayouts[] = {
    {0, 6}, {6, 6}, {12, 7}, {19, 4}, {23, 6}, {29, 6}, {35, 8}, {43, 11}, {54, 7}, {61, 6}, {67, 14}, {81, 6}, {87, 4},
};
static_assert(sizeof(kLayouts) / sizeof(kLayouts[0]) == static_cast<size_t>(Layout::Count), "a row per layout");
static_assert(kLayouts[static_cast<size_t>(Layout::Count) - 1].first +
                      kLayouts[static_cast<size_t>(Layout::Count) - 1].count ==
                  sizeof(kSlots) / sizeof(kSlots[0]),
              "kLayouts covers kSlots exactly");

Page makePage(const Layout layout, const std::initializer_list<Widget> widgets) {
  Page page;
  page.layout = layout;
  int i = 0;
  for (const Widget widget : widgets) page.widgets[i++] = widget;
  return page;
}

void resetEntry(PageEntry& entry, const Template origin) {
  entry.origin = origin;
  entry.flags = 0;
  memset(entry.name, 0, sizeof(entry.name));
  entry.page = Page{};
}
}  // namespace

// In place: GCC's ESP32 toolchains fail to compile the assignment of a Config{}
// temporary, which would also take 1 KB of stack.
void clear(Config& config) {
  config.pageCount = 3;
  constexpr Template kDefaults[kMaxPages] = {Template::Home, Template::Library, Template::Stats, Template::Empty,
                                             Template::Empty};
  for (int i = 0; i < kMaxPages; i++) resetEntry(config.pages[i], kDefaults[i]);
  std::fill(std::begin(config.shelves), std::end(config.shelves), BookOrbitHomeShelfSource{});
  std::fill(std::begin(config.layouts), std::end(config.layouts), CustomLayout{});
}

Layout customLayout(const int index) { return static_cast<Layout>(kFirstCustomLayout + index); }

int customLayoutIndex(const Layout layout) {
  const int index = static_cast<int>(layout) - kFirstCustomLayout;
  return index >= 0 && index < kMaxCustomLayouts ? index : -1;
}

int slotCount(const Config& config, const Layout layout) {
  if (layout < Layout::Count) return kLayouts[static_cast<size_t>(layout)].count;
  const int custom = customLayoutIndex(layout);
  return custom >= 0 ? config.layouts[custom].count : 0;
}

Slot slotAt(const Config& config, const Layout layout, const int index) {
  if (index < 0 || index >= slotCount(config, layout)) return Slot{0, 0, 0, 0};
  if (layout < Layout::Count) return kSlots[kLayouts[static_cast<size_t>(layout)].first + index];
  return config.layouts[customLayoutIndex(layout)].slots[index];
}

Page defaultPage(const Template origin, const DefaultInputs& inputs) {
  using W = Widget;
  switch (origin) {
    case Template::Home:
      // The book first (beta.4): its cover, title and progress, a band of three figures (the
      // week, the streak, the books finished), the other books being read, the BookOrbit
      // account.
      if (inputs.stats) return makePage(Layout::Focus, {W::CurrentBook, W::Week, W::AlsoReading, W::BookOrbit});
      return makePage(Layout::Reading, {W::CurrentBook, W::BookOrbit, W::AlsoReading, W::Card});
    case Template::Library: {
      Page library = makePage(Layout::Library, {W::Shelf, W::Shelf, W::Catalog, W::Authors, W::Series, W::Card});
      library.shelves[0] = kDefaultTopShelf;
      library.shelves[1] = kDefaultBottomShelf;
      return library;
    }
    case Template::Stats: {
      // The OrbitInk design system's statistics: the week first, with its total and its
      // days, then the records, the year's heatmap, and the server's highlight of the day
      // or this device's reading habits without one.
      const W last = inputs.highlight ? W::Highlight : W::Activity;
      return makePage(Layout::Reading, {W::Week, W::Records, W::Year, last});
    }
    case Template::Empty:
    case Template::Count:
      break;
  }
  return makePage(Layout::Mosaic, {});
}

Page shownPage(const Config& config, const int page, const DefaultInputs& inputs) {
  if (page < 0 || page >= config.pageCount) return defaultPage(page == 0 ? Template::Home : Template::Empty, inputs);
  const PageEntry& entry = config.pages[page];
  if ((entry.flags & PAGE_CUSTOM) != 0) return entry.page;
  return defaultPage(entry.origin, inputs);
}

}  // namespace BookOrbitHomePages
