#include <gtest/gtest.h>

#include "BookOrbitHomePagesStore.h"

namespace pages = BookOrbitHomePages;
using pages::Layout;
using pages::Slot;
using pages::Template;
using pages::Widget;

namespace {
bool allowedSize(const Slot& slot) {
  switch (slot.columns) {
    case 1:
      return slot.rows == 1;
    case 2:
    case 4:
      return slot.rows == 1 || slot.rows == 2;
    default:
      return false;
  }
}

int widgetCount(const pages::Page& page) {
  int count = 0;
  for (const Widget widget : page.widgets) count += widget != Widget::None;
  return count;
}

class BookOrbitHomePagesTest : public ::testing::Test {};
}  // namespace

TEST_F(BookOrbitHomePagesTest, EveryLayoutTilesTheGridExactly) {
  const pages::Config config;
  for (int l = 0; l < static_cast<int>(Layout::Count); l++) {
    const auto layout = static_cast<Layout>(l);
    const int count = pages::slotCount(config, layout);
    ASSERT_GT(count, 0) << "layout " << l;
    ASSERT_LE(count, pages::kMaxSlots) << "layout " << l;
    int covered[pages::kRows][pages::kColumns] = {};
    int previousRow = -1;
    int previousColumn = -1;
    for (int i = 0; i < count; i++) {
      const Slot slot = pages::slotAt(config, layout, i);
      EXPECT_TRUE(allowedSize(slot)) << "layout " << l << " slot " << i;
      ASSERT_LE(slot.column + slot.columns, pages::kColumns) << "layout " << l << " slot " << i;
      ASSERT_LE(slot.row + slot.rows, pages::kRows) << "layout " << l << " slot " << i;
      // Reading order: the buttons walk slots top to bottom, then left to right.
      EXPECT_TRUE(slot.row > previousRow || (slot.row == previousRow && slot.column > previousColumn))
          << "layout " << l << " slot " << i << " is out of reading order";
      previousRow = slot.row;
      previousColumn = slot.column;
      for (int r = slot.row; r < slot.row + slot.rows; r++) {
        for (int c = slot.column; c < slot.column + slot.columns; c++) covered[r][c]++;
      }
    }
    for (int r = 0; r < pages::kRows; r++) {
      for (int c = 0; c < pages::kColumns; c++) {
        EXPECT_EQ(covered[r][c], 1) << "layout " << l << " cell " << c << "," << r;
      }
    }
  }
}

TEST_F(BookOrbitHomePagesTest, OutOfRangeSlotsAreEmpty) {
  const pages::Config config;
  EXPECT_EQ(pages::slotAt(config, Layout::Home, -1).columns, 0);
  EXPECT_EQ(pages::slotAt(config, Layout::Home, pages::slotCount(config, Layout::Home)).columns, 0);
  EXPECT_EQ(pages::slotCount(config, Layout::Count), 0);
  // A free custom layout, and numbers past the custom ones.
  EXPECT_EQ(pages::slotCount(config, pages::customLayout(0)), 0);
  EXPECT_EQ(pages::slotCount(config, pages::customLayout(pages::kMaxCustomLayouts)), 0);
  EXPECT_EQ(pages::customLayoutIndex(Layout::Compact), -1);
  EXPECT_EQ(pages::customLayoutIndex(pages::customLayout(4)), 4);
}

TEST_F(BookOrbitHomePagesTest, DefaultsFillEverySlotOfTheirLayout) {
  const pages::Config config;
  for (const bool stats : {false, true}) {
    const pages::DefaultInputs inputs{stats};
    for (const Template origin : {Template::Home, Template::Library}) {
      const pages::Page page = pages::defaultPage(origin, inputs);
      const int slots = pages::slotCount(config, page.layout);
      EXPECT_EQ(widgetCount(page), slots) << "template " << static_cast<int>(origin);
      for (int i = 0; i < slots; i++) EXPECT_NE(page.widgets[i], Widget::None);
    }
  }
}

TEST_F(BookOrbitHomePagesTest, DefaultsFollowTodaysScreens) {
  // The book first (beta.4): the book, the week's figures, the other books being read, the
  // BookOrbit account.
  const pages::Page home = pages::defaultPage(Template::Home, {true});
  EXPECT_EQ(home.layout, Layout::Focus);
  EXPECT_EQ(home.widgets[0], Widget::CurrentBook);
  EXPECT_EQ(home.widgets[1], Widget::Week);
  EXPECT_EQ(home.widgets[2], Widget::AlsoReading);
  EXPECT_EQ(home.widgets[3], Widget::BookOrbit);

  const pages::Page reading = pages::defaultPage(Template::Home, {false});
  EXPECT_EQ(reading.layout, Layout::Reading);
  EXPECT_EQ(reading.widgets[3], Widget::Card);

  // Library's shelves are the ones the BookOrbit settings chose.
  const pages::Page library = pages::defaultPage(Template::Library, {});
  EXPECT_EQ(library.layout, Layout::Library);
  EXPECT_EQ(library.widgets[0], Widget::Shelf);
  EXPECT_EQ(library.shelves[0], pages::kDefaultTopShelf);
  EXPECT_EQ(library.widgets[1], Widget::Shelf);
  EXPECT_EQ(library.shelves[1], pages::kDefaultBottomShelf);

  const pages::Page empty = pages::defaultPage(Template::Empty, {});
  EXPECT_EQ(empty.layout, Layout::Mosaic);
  EXPECT_EQ(widgetCount(empty), 0);
}

TEST_F(BookOrbitHomePagesTest, TheHomeIsOnePage) {
  // The Home cannot be customised: it shows its template's screen, and nothing follows it.
  pages::Config config;
  EXPECT_EQ(config.pageCount, 1);
  pages::clear(config);
  EXPECT_EQ(config.pageCount, 1);
  const pages::DefaultInputs inputs{true};
  const pages::Page shown = pages::shownPage(config, 0, inputs);
  const pages::Page expected = pages::defaultPage(Template::Home, inputs);
  EXPECT_EQ(shown.layout, expected.layout);
  for (int slot = 0; slot < pages::kMaxSlots; slot++) {
    EXPECT_EQ(shown.widgets[slot], expected.widgets[slot]) << "slot " << slot;
  }
  EXPECT_EQ(widgetCount(pages::shownPage(config, 1, inputs)), 0);
}
