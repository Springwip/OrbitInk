#pragma once

#include <BookOrbitHomeShelfSource.h>

#include <cstdint>

/**
 * The BookOrbit Home's pages: Home, Library and Stats, each one of the layouts of its
 * grid of 4 columns by 6 rows with a widget in each of the layout's slots.
 *
 * Each page follows its template's screen (defaultPage()), which adapts to the reading
 * stats setting and to what the snapshot holds. The Home cannot be customised: nothing
 * is saved. Cells and slots only: pixels are BookOrbitHomeLayout's, so the syncs can
 * read this without the UI.
 */
namespace BookOrbitHomePages {

constexpr int kColumns = 4;
constexpr int kRows = 6;
constexpr int kMaxPages = 5;
constexpr int kMaxSlots = 16;
// The different shelves the pages list together: the syncs fetch each of them.
constexpr int kMaxShelves = 6;
constexpr int kMaxCustomLayouts = 5;
constexpr int kNameSize = 24;  // a page's or a layout's name in UTF-8, its terminator included

// Saved by number: append only.
enum class Widget : uint8_t {
  None = 0,
  CurrentBook = 1,
  AlsoReading = 2,
  Streak = 3,
  Week = 4,
  Goal = 5,
  Forecast = 6,
  Year = 7,
  TimeOfDay = 8,
  Weekdays = 9,
  Records = 10,
  Activity = 11,
  Highlight = 12,
  Badge = 13,
  Shelf = 14,  // lists the slot's source (Page::shelves)
  Catalog = 15,
  Authors = 16,
  Series = 17,
  Card = 18,
  BookOrbit = 19,
  Count
};

// Saved by number: append only. The custom layouts take the numbers from
// kFirstCustomLayout on.
enum class Layout : uint8_t {
  Home = 0,       // today's Home page
  Library = 1,    // today's Library page
  Stats = 2,      // today's Stats page
  Reading = 3,    // the Home page without reading stats
  StatsWide = 4,  // the Stats page without a badge to earn
  Mosaic = 5,
  Dashboard = 6,
  Magazine = 7,
  Columns = 8,
  Bands = 9,
  Compact = 10,
  Essentials = 11,  // the compact Home (OrbitInk design system): the book, two figures, goal, status
  Focus = 12,       // the book first: cover, title and progress, three figures, the other books, the account
  Count
};
constexpr uint8_t kFirstCustomLayout = 0x80;

Layout customLayout(int index);
// Which of Config::layouts it is; -1 for a built-in layout.
int customLayoutIndex(Layout layout);

// What a page started as: its default screen, and what Reset brings back. Home is the
// first page's, and only its. Saved by number: append only.
enum class Template : uint8_t { Home = 0, Library = 1, Stats = 2, Empty = 3, Count };

// A rectangle of cells inside the grid, starting on any column it fits from.
struct Slot {
  uint8_t column;
  uint8_t row;
  uint8_t columns;
  uint8_t rows;
};

// A layout drawn on the device: its tiles in reading order, top to bottom, then left to
// right. Cells can stay empty. No tile leaves it free, and nameless.
struct CustomLayout {
  uint8_t count = 0;
  Slot slots[kMaxSlots] = {};
  char name[kNameSize] = {};  // empty: "Custom" and its number, in the device's language
};

// A Shelf slot's source: one of Config::shelves, or the BookOrbit settings' top and
// bottom shelves, which the Library page lists by default.
constexpr uint8_t kDefaultTopShelf = kMaxShelves;
constexpr uint8_t kDefaultBottomShelf = kMaxShelves + 1;

struct Page {
  Layout layout = Layout::Home;
  Widget widgets[kMaxSlots] = {};
  uint8_t shelves[kMaxSlots] = {};  // per Shelf slot, the source it lists
};

constexpr uint8_t PAGE_CUSTOM = 1;  // the saved page replaces the template's

struct PageEntry {
  Template origin = Template::Empty;
  uint8_t flags = 0;
  char name[kNameSize] = {};  // empty: the template's own name
  Page page;                  // what the page shows once PAGE_CUSTOM
};

// About 1 KB. Starts as the default three pages, as clear() leaves it.
struct Config {
  Config() {
    pages[0].origin = Template::Home;
    pages[1].origin = Template::Library;
    pages[2].origin = Template::Stats;
  }

  uint8_t pageCount = 3;
  PageEntry pages[kMaxPages];
  // Shelves of a page's own: none since the Home cannot be customised.
  BookOrbitHomeShelfSource shelves[kMaxShelves] = {};
  CustomLayout layouts[kMaxCustomLayouts] = {};
};

// Back to the default three pages, no layout drawn.
void clear(Config& config);

// A layout's slots, in reading order. None for an unknown layout or a free custom one.
int slotCount(const Config& config, Layout layout);
Slot slotAt(const Config& config, Layout layout, int index);

// What today's screens adapt to.
struct DefaultInputs {
  bool stats = true;       // reading stats tracked
  bool badge = false;      // the snapshot names a next badge
  bool highlight = false;  // the snapshot carries a highlight of the day
};

// The template's screen. An Empty page is a mosaic left to fill.
Page defaultPage(Template origin, const DefaultInputs& inputs);

// What the page shows: its template's screen.
Page shownPage(const Config& config, int page, const DefaultInputs& inputs);

}  // namespace BookOrbitHomePages
