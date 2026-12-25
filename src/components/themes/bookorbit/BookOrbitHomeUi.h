#pragma once

#include <HalDisplay.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include "BookOrbitHomeLayout.h"
#include "BookOrbitHomeModel.h"
#include "BookOrbitHomePagesStore.h"
#include "BookOrbitHomeStops.h"
#include "components/themes/BaseTheme.h"

class CoverRegionCache;
class GfxRenderer;
class MappedInputManager;
struct BookOrbitHomePageContext;
struct BookOrbitHomeTile;

// The BookOrbit theme's Home: pages of tiles over the firmware's own status bar.
//
// Everything on screen comes from the SD card (BookOrbitHomeModel), so opening Home never
// waits on the network. The stop table (BookOrbitHomeStops) is computed once in begin()
// and stays immutable while the render task reads it, which lets loop() move the
// selection without taking the render lock. Moving the selection only touches the ring
// in the white gutter around a tile (see render()): no redraw, no SD read and no extra
// buffer. Each page is a layout of the grid with a widget per slot (BookOrbitHomePages),
// and each widget draws itself in its tile (widgets/BookOrbitHomeWidget.h).
struct StatisticsData;

class BookOrbitHomeTiles;

class BookOrbitHomeUi final {
 public:
  using Action = BookOrbitHomeStops::Action;
  using Stop = BookOrbitHomeStops::Stop;
  using Source = BookOrbitHomeSource;

  static constexpr int MAX_BOOKS = BookOrbitHomeLayout::kHomeBooks;
  static constexpr int TAP_PREVIOUS_PAGE = 100;
  static constexpr int TAP_NEXT_PAGE = 101;
  // The main navigation bar (touch boards, R3): Home, Library, BookOrbit, Settings.
  static constexpr int TAP_NAV_HOME = 103;
  static constexpr int TAP_NAV_LIBRARY = 104;
  static constexpr int TAP_NAV_CATALOG = 105;
  static constexpr int TAP_NAV_SETTINGS = 106;

  BookOrbitHomeUi(GfxRenderer& renderer, const MappedInputManager& mappedInput);
  ~BookOrbitHomeUi();

  // Reads what the pages show and lays them out. Call again when that data changed;
  // the next render() repaints the page.
  void begin(const Source& source);
  // A cover file was written since the covers were painted: all are drawn from the card
  // again. On the render task, or under the render lock.
  void coversChanged();

  // Paints the current page, or only moves the ring when that is all that changed.
  void render(HalDisplay::RefreshMode refreshMode);

  // Moves through the current page's tiles, wrapping at either end.
  void moveSelection(const int delta) { stops.moveSelection(delta); }
  void movePage(const int delta) { stops.movePage(delta); }
  // Null when the page has no stop to activate.
  const Stop* selectedStop() const { return stops.selectedStop(); }
  const Stop* stopAt(const int index) const { return stops.stopAt(index); }
  // The server book behind an OpenCatalogBook stop.
  const BookOrbitHomeBook* catalogBook(const int arg) const { return model.catalogBook(arg); }

  // The shelves the shown pages list and the covers they draw, at which sizes. Rescaling
  // a dithered 1-bit image aliases badly, so thumbnails are generated at each of them.
  void coverPlan(BookOrbitHomeStore::CoverPlan& out) const;
  // False when a page shown lists a shelf the snapshot lacks, which the next sync fetches.
  bool shelvesSynced() const;

  int pageOnScreen() const { return stops.pageAt(stops.currentPageIndex()); }
  void showPage(int page);

  // Empty when the book has no cover file to draw.
  static std::string coverPath(const RecentBook& book, int width, int height);
  // Whether a cover held from an earlier paint was drawn from that file, which was
  // therefore on the card. On the render task.
  bool coverPainted(const char* path) const;
  // The server's snapshot as begin() read it; null without one. On the render task, or
  // under the render lock.
  const BookOrbitHomeSnapshot* snapshot() const { return model.snapshot.get(); }
  // What the R3 Statistics screen shows, from the model's reading data. Under the render lock.
  void fillStatistics(StatisticsData& out) const;

 private:
  void loadModel(const Source& source);
  void layOut();
  void loadDataFor(BookOrbitHomePages::Widget widget);
  BookOrbitHomePageContext pageContext() const;
  // Whether a page of that template shows with what Home has now.
  bool templateShown(BookOrbitHomePages::Template origin) const;
  bool pageShown(int page) const;
  BookOrbitHomeTile tileAt(int page, int slot) const;
  void addPageStops(const BookOrbitHomePageContext& context, int page);
  void buildStops();
  // The page's name, its own or its template's, as its title shows it after Home's.
  void pageName(int page, char* out, size_t size) const;
  void drawTitle(int page) const;
  void drawTitleRow(const BookOrbitHomeTiles& tiles, const char* title, int pageCount, int currentPage) const;
  void drawTitleRow(const BookOrbitHomeTiles& tiles, const char* title, const char* counter) const;
  bool navBarShown() const;
  void drawNavBar() const;
  // The page dots' end of the book-first Home's sync line.
  Rect focusDotsRect() const;
  void drawPageDots(int y, bool atRight) const;
  void drawEditorialHeading() const;
  void paintPage(int page);
  void drawTopBar() const;
  void drawNavigation(int page) const;
  void drawRing(int stopIndex, bool state) const;
  void registerTouchTargets() const;
  uint32_t framebufferHash() const;

  GfxRenderer& renderer;
  const MappedInputManager& mappedInput;
  BookOrbitHomeModel model;
  BookOrbitHomeLayout::Grid layout;
  BookOrbitHomeLayout::Grid editorialLayout;  // the compact Home's (Layout::Essentials)
  BookOrbitHomeLayout::Grid focusLayout;      // the book-first Home's (Layout::Focus)
  const BookOrbitHomeLayout::Grid& gridFor(int page) const;
  // The book-first Home's, around the current book's title and author.
  BookOrbitHomeLayout::Grid focusGrid(int otherRows) const;
  BookOrbitHomeStops stops;
  // The pages as saved, read in begin(), and what each page shows: the saved pages or
  // today's screens.
  BookOrbitHomePages::Config config;
  std::array<BookOrbitHomePages::Page, BookOrbitHomePages::kMaxPages> pages{};
  // The covers of the pages already painted, on PSRAM boards (null elsewhere).
  std::unique_ptr<CoverRegionCache> covers;
  bool showRing = false;

  // What the framebuffer holds, owned by the render task.
  bool painted = false;
  bool repaintRequested = true;
  int paintedPage = -1;
  int paintedStop = -1;
  uint32_t paintedHash = 0;
  int pageTurnsSinceHalfRefresh = 0;
};
