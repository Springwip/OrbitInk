#include "BookOrbitHomeUi.h"

#include <Arduino.h>
#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AppCapabilities.h"
#include "BookOrbitHomeCovers.h"
#include "BookOrbitHomeText.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "UiFonts.h"
#include "activities/home/StatisticsActivity.h"
#include "components/CoverRegionCache.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIconSet.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "reading/GlobalReadingStats.h"

namespace {
using BookOrbitHomeLayout::kMargin;
using BookOrbitHomeLayout::kRingWidth;
using BookOrbitHomePages::Widget;

constexpr int kTopBarHeight = ORBITINK_UI_PX(22);

const char* greeting(const ReadingStatsDateTime& now) {
  if (now.hour >= 5 && now.hour < 12) return tr(STR_HOME_GOOD_MORNING);
  if (now.hour >= 12 && now.hour < 18) return tr(STR_HOME_GOOD_AFTERNOON);
  return tr(STR_HOME_GOOD_EVENING);
}

void drawDottedFrame(const GfxRenderer& renderer, const Rect& rect) {
  constexpr int kDot = ORBITINK_UI_PX(4);
  for (int x = rect.x + ORBITINK_UI_PX(2); x < rect.x + rect.width - ORBITINK_UI_PX(2); x += kDot) {
    renderer.drawPixel(x, rect.y);
    renderer.drawPixel(x, rect.y + rect.height - 1);
  }
  for (int y = rect.y + ORBITINK_UI_PX(2); y < rect.y + rect.height - ORBITINK_UI_PX(2); y += kDot) {
    renderer.drawPixel(rect.x, y);
    renderer.drawPixel(rect.x + rect.width - 1, y);
  }
}

// Room for " 9" after the name, cut on a character boundary as the store cuts names.
void cutForNumber(char (&name)[BookOrbitHomePages::kNameSize]) {
  size_t length = std::min(strlen(name), sizeof(name) - 3);
  while (length > 0 && (static_cast<uint8_t>(name[length]) & 0xC0) == 0x80) length--;
  name[length] = '\0';
}
}  // namespace

BookOrbitHomeUi::BookOrbitHomeUi(GfxRenderer& renderer, const MappedInputManager& mappedInput)
    : renderer(renderer), mappedInput(mappedInput) {
  if (psramHeapAvailable()) covers = makeUniqueNoThrow<CoverRegionCache>(renderer);
}

BookOrbitHomeUi::~BookOrbitHomeUi() = default;

void BookOrbitHomeUi::begin(const Source& source) {
  BookOrbitHomePages::clear(config);
  loadModel(source);
  // Whatever changed the data may have brought a cover that was missing.
  if (covers) covers->forgetMissing();
  layOut();
}

void BookOrbitHomeUi::coversChanged() {
  if (covers) covers->invalidate();
  repaintRequested = true;
}

void BookOrbitHomeUi::loadModel(const Source& source) {
  // SETTINGS is read here and in render(), never in the model: GCC inlines a store's
  // getInstance(), static constructor and all, into a file that calls it only once,
  // which costs the C3 about 500 bytes of flash per such file.
  model.load(source, SETTINGS.shouldTrackReadingStats());
}

// The covers already painted stay: their keys hold the file and the place each was drawn
// at, so a cover laid out elsewhere is simply another one (CoverRegionCache::keyFor()).
void BookOrbitHomeUi::layOut() {
  showRing = !mappedInput.hasTouch();
  layout = BookOrbitHomeLayout::grid(renderer);
  editorialLayout = BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Essentials, model.hasCurrentBook());
  focusLayout = focusGrid(BookOrbitHomeLayout::kFocusTallRows);

  const BookOrbitHomeSnapshot* serverSnapshot = model.snapshot.get();
  BookOrbitHomePages::DefaultInputs inputs;
  inputs.stats = model.showStats;
  inputs.badge = serverSnapshot && serverSnapshot->badgeThreshold > 0;
  inputs.highlight = serverSnapshot && serverSnapshot->highlightText[0] != '\0';
  for (int i = 0; i < BookOrbitHomePages::kMaxPages; i++) {
    pages[static_cast<size_t>(i)] = BookOrbitHomePages::shownPage(config, i, inputs);
    if (!pageShown(i)) continue;
    const BookOrbitHomePages::Page& page = pages[static_cast<size_t>(i)];
    for (int slot = 0; slot < BookOrbitHomePages::slotCount(config, page.layout); slot++) {
      loadDataFor(page.widgets[slot]);
    }
  }
  // The book-first Home lists as many other books as there are (the server's included,
  // read just above), up to what the screen holds; absent rows collapse.
  focusLayout = focusGrid(model.rowCount);

  buildStops();
  repaintRequested = true;
}

// What only some widgets show is read from the card once a page shows one of them; the
// model reads each once per load.
void BookOrbitHomeUi::loadDataFor(const Widget widget) {
  if (widget == Widget::Card) model.loadCard();
  if (widget == Widget::AlsoReading || widget == Widget::Shelf) model.loadServerBooks();
}

void BookOrbitHomeUi::buildStops() {
  static_assert(BookOrbitHomeStops::MAX_PAGES == BookOrbitHomePages::kMaxPages, "a stop page per page");
  std::array<bool, BookOrbitHomePages::kMaxPages> shown{};
  for (int i = 0; i < BookOrbitHomePages::kMaxPages; i++) shown[static_cast<size_t>(i)] = pageShown(i);
  stops.reset(shown);
  const BookOrbitHomePageContext context = pageContext();
  for (int i = 0; i < BookOrbitHomePages::kMaxPages; i++) {
    stops.startPage(i);
    if (!shown[static_cast<size_t>(i)]) continue;
    addPageStops(context, i);
  }
  stops.startPage(BookOrbitHomePages::kMaxPages);
}

BookOrbitHomePageContext BookOrbitHomeUi::pageContext() const {
  return BookOrbitHomePageContext{renderer, BookOrbitHomeTiles(renderer, covers.get()), model, layout, showRing};
}

void BookOrbitHomeUi::showPage(const int page) {
  stops.showPage(page);
  repaintRequested = true;
}

bool BookOrbitHomeUi::pageShown(const int page) const {
  return page >= 0 && page < config.pageCount && templateShown(config.pages[page].origin);
}

// A Library page needs a snapshot and a Stats page tracked reading, whatever they show.
// Home and the pages started empty always show.
bool BookOrbitHomeUi::templateShown(const BookOrbitHomePages::Template origin) const {
  switch (origin) {
    case BookOrbitHomePages::Template::Library:
      return model.snapshot != nullptr;
    case BookOrbitHomePages::Template::Stats:
      return model.showStats;
    case BookOrbitHomePages::Template::Home:
    case BookOrbitHomePages::Template::Empty:
    case BookOrbitHomePages::Template::Count:
      break;
  }
  return true;
}

BookOrbitHomeLayout::Grid BookOrbitHomeUi::focusGrid(const int otherRows) const {
  const RecentBook* book = model.hasCurrentBook() ? &model.data.books->front() : nullptr;
  return BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Focus, book != nullptr, otherRows,
                                   book ? BookOrbitHomeText::bookTitle(*book) : nullptr,
                                   book ? book->author.c_str() : nullptr);
}

const BookOrbitHomeLayout::Grid& BookOrbitHomeUi::gridFor(const int page) const {
  const BookOrbitHomePages::Layout shown = pages[static_cast<size_t>(page)].layout;
  if (shown == BookOrbitHomePages::Layout::Essentials) return editorialLayout;
  return shown == BookOrbitHomePages::Layout::Focus ? focusLayout : layout;
}

BookOrbitHomeTile BookOrbitHomeUi::tileAt(const int page, const int slot) const {
  return BookOrbitHomeCovers::slotTile(gridFor(page), config, pages[static_cast<size_t>(page)], slot);
}

// In slot order, which is the order the buttons walk.
void BookOrbitHomeUi::addPageStops(const BookOrbitHomePageContext& context, const int page) {
  const auto& shown = pages[static_cast<size_t>(page)];
  const bool syncAction = gridFor(page).editorial && !gridFor(page).focus && model.hasAccount;
  for (int slot = 0; slot < BookOrbitHomePages::slotCount(config, shown.layout); slot++) {
    const BookOrbitHomeWidget* widget = BookOrbitHomeWidgets::find(shown.widgets[slot]);
    const BookOrbitHomeTile tile = tileAt(page, slot);
    if (widget != nullptr && tile.rect.height > 0) widget->addStops(context, tile, stops);
    // R3 01-home's heading sync action. R3 lists it first; it comes second here so that
    // Confirm on a fresh Home still resumes the book, as the physical buttons always did.
    if (slot == 0 && syncAction) {
      stops.add(OrbitInkUi::headingActionRect(renderer), 0, BookOrbitHomeLayout::kRingOutset,
                BookOrbitHomeStops::Action::Refresh);
    }
  }
  // The heading's "…", last so that Confirm on a fresh Home still resumes the book.
  if (gridFor(page).focus) {
    stops.add(OrbitInkUi::headingActionRect(renderer), 0, 0, BookOrbitHomeStops::Action::OpenMenu);
  }
}

void BookOrbitHomeUi::coverPlan(BookOrbitHomeStore::CoverPlan& out) const {
  out.clear();
  for (int i = 0; i < config.pageCount; i++) {
    if (pageShown(i)) BookOrbitHomeCovers::addPage(gridFor(i), config, pages[static_cast<size_t>(i)], out);
  }
}

bool BookOrbitHomeUi::shelvesSynced() const {
  if (!model.snapshot) return true;
  for (int i = 0; i < config.pageCount; i++) {
    if (!pageShown(i)) continue;
    const BookOrbitHomePages::Page& page = pages[static_cast<size_t>(i)];
    for (int slot = 0; slot < BookOrbitHomePages::slotCount(config, page.layout); slot++) {
      if (page.widgets[slot] != Widget::Shelf) continue;
      if (model.shelfIndex(BookOrbitHomeCovers::shelfSource(config, page.shelves[slot])) < 0) return false;
    }
  }
  return true;
}

std::string BookOrbitHomeUi::coverPath(const RecentBook& book, const int width, const int height) {
  return BookOrbitHomeTiles::coverPath(book, width, height);
}

bool BookOrbitHomeUi::coverPainted(const char* path) const {
  return covers && covers->holdsFile(CoverRegionCache::fileKey(path));
}

uint32_t BookOrbitHomeUi::framebufferHash() const {
  // FNV-1a over 32-bit words: well under a millisecond for 48 KB. It lets render() trust
  // the framebuffer without tracking everything else that can draw into it (popups,
  // child activities, the frontlight panel).
  const uint8_t* buffer = renderer.getFrameBuffer();
  if (buffer == nullptr) return 0;
  const size_t size = renderer.getBufferSize();
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i + sizeof(uint32_t) <= size; i += sizeof(uint32_t)) {
    uint32_t word;
    memcpy(&word, buffer + i, sizeof(word));
    hash = (hash ^ word) * 16777619u;
  }
  return hash;
}

void BookOrbitHomeUi::render(const HalDisplay::RefreshMode refreshMode) {
  const int pageIndexNow = std::clamp(stops.currentPageIndex(), 0, stops.pageCount() - 1);
  const int page = stops.pageAt(pageIndexNow);
  const int stop = showRing ? stops.selectedStopIndex(pageIndexNow) : -1;

  const bool samePage = painted && !repaintRequested && paintedPage == pageIndexNow;
  if (samePage && refreshMode == HalDisplay::FAST_REFRESH && framebufferHash() == paintedHash) {
    registerTouchTargets();
    if (stop == paintedStop) return;
    drawRing(paintedStop, false);
    drawRing(stop, true);
    drawTopBar();
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  } else {
    HalDisplay::RefreshMode mode = refreshMode;
    if (painted && paintedPage != pageIndexNow && mode == HalDisplay::FAST_REFRESH) {
      // Page turns repaint a large share of the panel, so they pay the user's refresh
      // cadence like the reader's page turns do.
      if (++pageTurnsSinceHalfRefresh >= SETTINGS.getRefreshFrequency()) {
        pageTurnsSinceHalfRefresh = 0;
        mode = HalDisplay::HALF_REFRESH;
      }
    }
    const unsigned long paintStart = millis();
    paintPage(page);
    LOG_DBG("HOME", "Page %d painted in %lu ms", page, millis() - paintStart);
    drawRing(stop, true);
    registerTouchTargets();
    renderer.displayBuffer(mode);
    // The big numbers come from a compressed reader font, whose decompressed glyph group
    // takes about 10 KB. Home has no use for it until the next paint.
    if (auto* fontCache = renderer.getFontCacheManager()) fontCache->clearCache();
  }

  painted = true;
  repaintRequested = false;
  paintedPage = pageIndexNow;
  paintedStop = stop;
  paintedHash = framebufferHash();
}

void BookOrbitHomeUi::registerTouchTargets() const {
  const int currentPage = stops.currentPageIndex();
  const int first = stops.pageFirstStopIndex(currentPage);
  const int count = stops.pageStopCount(currentPage);
  for (int i = first; i < first + count; i++) {
    const Stop& stop = *stops.stopAt(i);
    TouchRegistry::getInstance().add(Rect{stop.x, stop.y, stop.width, stop.height}, i, TouchRegistry::Item);
  }
  if (showRing) return;
  if (navBarShown()) {
    // The page dots' strip turns the custom pages: its left half back, its right half on
    // (swipes and the Left/Right buttons still do too).
    if (stops.pageCount() > 1 && gridFor(stops.pageAt(currentPage)).focus) {
      // The book-first Home shares the strip with its sync line: the dots' end of it only.
      const Rect strip = focusDotsRect();
      const int half = strip.width / 2;
      TouchRegistry::getInstance().add(Rect{strip.x, strip.y, half, strip.height}, TAP_PREVIOUS_PAGE,
                                       TouchRegistry::Item);
      TouchRegistry::getInstance().add(Rect{strip.x + half, strip.y, strip.width - half, strip.height}, TAP_NEXT_PAGE,
                                       TouchRegistry::Item);
    } else if (stops.pageCount() > 1) {
      const int stripHeight = OrbitInkTokens::r3(30);
      const int stripTop = OrbitNavBar::top(renderer) - stripHeight;
      const int half = renderer.getScreenWidth() / 2;
      TouchRegistry::getInstance().add(Rect{0, stripTop, half, stripHeight}, TAP_PREVIOUS_PAGE, TouchRegistry::Item);
      TouchRegistry::getInstance().add(Rect{half, stripTop, renderer.getScreenWidth() - half, stripHeight},
                                       TAP_NEXT_PAGE, TouchRegistry::Item);
    }
    for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
      const Rect cell = OrbitNavBar::cell(renderer, i);
      TouchRegistry::getInstance().add(Rect{cell.x, cell.y, cell.width, cell.height}, TAP_NAV_HOME + i,
                                       TouchRegistry::Item);
    }
    return;
  }
  const int footerY = renderer.getScreenHeight() - UITheme::getInstance().getMetrics().buttonHintsHeight - 40;
  const int footerWidth = renderer.getScreenWidth() / 3;
  TouchRegistry::getInstance().add(Rect{0, footerY, footerWidth, 40}, TAP_PREVIOUS_PAGE, TouchRegistry::Item);
  TouchRegistry::getInstance().add(Rect{renderer.getScreenWidth() - footerWidth, footerY, footerWidth, 40},
                                   TAP_NEXT_PAGE, TouchRegistry::Item);
}

void BookOrbitHomeUi::drawRing(const int stopIndex, const bool state) const {
  const Stop* stop = stops.stopAt(stopIndex);
  if (stop == nullptr || !showRing) return;
  const int outset = stop->ringOutset;
  renderer.drawRoundedRect(stop->x - outset, stop->y - outset, stop->width + 2 * outset, stop->height + 2 * outset,
                           kRingWidth, stop->radius + outset, state);
}

void BookOrbitHomeUi::drawTopBar() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(
      renderer,
      Rect{0, metrics.topPadding, renderer.getScreenWidth(), kTopBarHeight + UITheme::getTopStatusBarInset(renderer)},
      nullptr);
}

bool BookOrbitHomeUi::navBarShown() const { return !showRing; }

void BookOrbitHomeUi::drawNavBar() const { OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home); }

Rect BookOrbitHomeUi::focusDotsRect() const {
  using OrbitInkTokens::r3;
#if ORBITINK_UI_DENSITY_HIGH
  const int height = BookOrbitHomeLayout::kFocusAccountHeight;
  const int left = OrbitInkTokens::kMargin + BookOrbitHomeLayout::kFocusAccountWidth;
#else
  const int height = r3(BookOrbitHomeLayout::kFocusAccountHeight);
  const int left = OrbitInkTokens::kMargin + r3(BookOrbitHomeLayout::kFocusAccountWidth);
#endif
  return Rect{left, OrbitNavBar::top(renderer) - height, renderer.getScreenWidth() - left, height};
}

void BookOrbitHomeUi::drawPageDots(const int y, const bool atRight) const {
  const int pageCount = stops.pageCount();
  if (pageCount < 2) return;
  const BookOrbitHomeTiles tiles(renderer);
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kRadius = 3;
  constexpr int kPitch = 46;
#else
  constexpr int kRadius = ORBITINK_UI_PX(4);
  constexpr int kPitch = ORBITINK_UI_PX(18);
#endif
#if !ORBITINK_UI_DENSITY_HIGH
  if (atRight) {
    // Two 8 px dots, the last one 11 px from the margin.
    constexpr int kSize = 8, kStep = 31, kEnd = 11;
    int left = renderer.getScreenWidth() - OrbitInkTokens::kMargin - kEnd - kSize - (pageCount - 1) * kStep;
    for (int i = 0; i < pageCount; i++, left += kStep) {
      if (i == stops.currentPageIndex()) {
        renderer.fillRoundedRect(left, y - kSize / 2, kSize, kSize, kSize / 2, Color::Black);
      } else {
        renderer.drawRoundedRect(left, y - kSize / 2, kSize, kSize, 1, kSize / 2, true);
      }
    }
    return;
  }
#endif
  const int span = (pageCount - 1) * kPitch;
  // The Metalio's last dot is in the middle of its 46 px target against the margin.
  constexpr int kInset = ORBITINK_UI_DENSITY_HIGH ? 19 : 0;
  int x = atRight ? renderer.getScreenWidth() - OrbitInkTokens::kMargin - kInset - span - 2 * kRadius -
                        (ORBITINK_UI_DENSITY_HIGH ? 1 : 0)
                  : (renderer.getScreenWidth() - span) / 2 - kRadius;
  for (int i = 0; i < pageCount; i++, x += kPitch)
    tiles.drawDot(x, y - kRadius, kRadius, i == stops.currentPageIndex());
}

// R3 01-home's heading: the status band, "My reading" with the greeting under it, and the
// sync action at the right when there is a BookOrbit account to sync with.
void BookOrbitHomeUi::drawEditorialHeading() const {
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_HOME_MY_READING), model.hasToday ? greeting(model.today) : nullptr,
                          model.hasAccount ? &ORBITINK_ICON(sync) : nullptr);
}

void BookOrbitHomeUi::drawNavigation(const int page) const {
  if (navBarShown()) {
    // Not in R2, which shows one page: the custom pages stay, and these dots say so.
    if (gridFor(page).focus) {
      const Rect strip = focusDotsRect();
      drawPageDots(strip.y + strip.height / 2 - (ORBITINK_UI_DENSITY_HIGH ? 10 : 0), true);
    } else {
      drawPageDots(OrbitNavBar::top(renderer) - OrbitInkTokens::r3(10), false);
    }
    drawNavBar();
    return;
  }
  if (showRing) {
    const auto labels =
        mappedInput.mapLabels(tr(STR_MENU), tr(STR_OPEN), tr(STR_HOME_PAGE_PREVIOUS), tr(STR_HOME_PAGE_NEXT));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    return;
  }
  const int currentPage = stops.currentPageIndex();
  const int y = renderer.getScreenHeight() - 40;
  if (currentPage > 0) drawLucideIcon(renderer, HOME_ICON(prev), kMargin + 2, y + 8);
  if (currentPage < stops.pageCount() - 1) {
    drawLucideIcon(renderer, HOME_ICON(next), renderer.getScreenWidth() - kMargin - 26, y + 8);
  }
  char name[BookOrbitHomePages::kNameSize];
  pageName(page, name, sizeof(name));
  const int width = renderer.getTextWidth(UI_10_FONT_ID, name, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, (renderer.getScreenWidth() - width) / 2, y + 7, name, true, EpdFontFamily::BOLD);
}

// OrbitInk chrome: a custom page's title on the shared heading line, as on every other
// page (the page dots stay above the navigation bar, a layout counter goes under the
// title); otherwise the OrbitInk title row.
void BookOrbitHomeUi::drawTitleRow(const BookOrbitHomeTiles& tiles, const char* title, const int pageCount,
                                   const int currentPage) const {
  if (OrbitInkUi::chromeApplies()) return OrbitInkUi::drawHeading(renderer, title, nullptr, nullptr);
  tiles.drawTitleRow(title, pageCount, currentPage);
}

void BookOrbitHomeUi::drawTitleRow(const BookOrbitHomeTiles& tiles, const char* title, const char* counter) const {
  if (OrbitInkUi::chromeApplies()) {
    if (!counter || !counter[0]) return OrbitInkUi::drawHeading(renderer, title, nullptr, nullptr);
    char line[96];
    snprintf(line, sizeof(line), "%s (%s)", title, counter);
    return OrbitInkUi::drawHeading(renderer, line, nullptr, nullptr);
  }
  tiles.drawTitleRow(title, counter);
}

void BookOrbitHomeUi::drawTitle(const int page) const {
  const BookOrbitHomeTiles tiles(renderer);
  const int pageCount = stops.pageCount();
  const int currentPage = stops.currentPageIndex();
  char title[64];
  if (page > 0) {
    pageName(page, title, sizeof(title));
    return drawTitleRow(tiles, title, pageCount, currentPage);
  }
  const char* heading = model.hasToday ? greeting(model.today) : tr(STR_HOME);
  if (model.hasToday && model.snapshot && model.snapshot->displayName[0] != '\0') {
    snprintf(title, sizeof(title), "%s, %s", heading, model.snapshot->displayName);
  } else {
    snprintf(title, sizeof(title), "%s", heading);
  }
  drawTitleRow(tiles, title, pageCount, currentPage);
}

void BookOrbitHomeUi::paintPage(const int page) {
  if (covers) covers->beginPaint();
  renderer.clearScreen();
  const bool editorial = gridFor(page).editorial;
  if (editorial && gridFor(page).focus) {
    // beta4.json `home`: the status band, "Home" on the heading line and "…" at the right
    // (files, transfers and annotations).
    OrbitInkUi::drawStatusBand(renderer);
#if ORBITINK_UI_DENSITY_HIGH
    // The Metalio: the firmware's name, the day before the "…".
    const int nameFont = uiFont(UiFace::Title690, 57, -40);
    OrbitInkUi::drawText(renderer, nameFont, Rect{OrbitInkTokens::kMargin, 60, 400, 80}, 118, "OrbitInk");
    const freeink::Icon& more = ORBITINK_ICON(more);
    const int moreX = renderer.getScreenWidth() - OrbitInkTokens::kMargin - 10 - more.w;
    drawLucideIcon(renderer, more, moreX, 87);
    if (model.hasToday) {
      char date[24];
      BookOrbitHomeText::formatShortDate(model.today.date, date, sizeof(date));
      const Rect box{moreX - 23 - 200, 88, 200, 32};
      OrbitInkUi::drawText(renderer, uiFont(UiFace::Sans530, 23), box, 111, date, OrbitInkUi::Align::End);
      OrbitInkUi::toneQuiet(renderer, box);
    }
#else
    // The title and the "…", 3 px higher than on the other pages.
    const freeink::Icon& more = ORBITINK_ICON(more);
    const int moreX = renderer.getScreenWidth() - OrbitInkTokens::kMargin - 5 - more.w;
    OrbitInkUi::drawTitle(renderer, tr(STR_HOME), OrbitInkTokens::kMargin, moreX - 10 - OrbitInkTokens::kMargin, true,
                          false);
    drawLucideIcon(renderer, more, moreX, OrbitInkUi::headerIconY(false));
#endif
  } else if (editorial) {
    drawEditorialHeading();
  } else {
    if (OrbitInkUi::chromeApplies()) {
      OrbitInkUi::drawStatusBand(renderer);
    } else {
      drawTopBar();
    }
    drawTitle(page);
  }
  const BookOrbitHomePageContext context = pageContext();
  const auto& shown = pages[static_cast<size_t>(page)];
  for (int slot = 0; slot < BookOrbitHomePages::slotCount(config, shown.layout); slot++) {
    const BookOrbitHomeWidget* widget = BookOrbitHomeWidgets::find(shown.widgets[slot]);
    const BookOrbitHomeTile tile = tileAt(page, slot);
    // The compact Home leaves out what its canvas has no room for (a zero-height slot).
    if (tile.rect.height <= 0 || widget == nullptr) continue;
    widget->draw(context, tile);
  }
  drawNavigation(page);
}

void BookOrbitHomeUi::pageName(const int page, char* out, const size_t size) const {
  BookOrbitHomeText::formatPageName(config, page, out, size);
}

void BookOrbitHomeUi::fillStatistics(StatisticsData& out) const {
  const BookOrbitHomeReadingData& reading = model.reading;
  out = StatisticsData{};
  out.hasToday = model.hasToday && model.showStats;
  if (out.hasToday) {
    out.weekDaysSoFar = static_cast<uint8_t>(model.dayOfWeek() + 1);
    out.monthLength = reading.monthLength;
    out.monthDaysSoFar = reading.monthDaysSoFar;
    out.month = model.today.date.month;
    out.yearDaysSoFar = reading.yearDaysSoFar;
    out.weekMinutes = reading.calendarWeekMinutes;
    out.monthMinutes = reading.monthDayMinutes;
    out.yearMinutes = reading.yearMonthMinutes;
    const int days = std::min<int>(StatisticsData::RECENT_DAYS, reading.yearCellCount);
    for (int i = 0; i < days; i++) {
      out.recentLevels[StatisticsData::RECENT_DAYS - 1 - i] = reading.yearLevel(reading.yearCellCount - 1 - i);
    }
    out.allReaders = model.snapshot.get() != nullptr;
  }
  if (model.data.stats != nullptr) {
    const GlobalReadingStats& stats = *model.data.stats;
    out.finishedBooks = stats.completedBooks;
    out.pagesRead = stats.totalPagesTurned;
    out.sessions = stats.totalSessions;
    out.readingSeconds = stats.totalReadingSeconds;
  }
  out.bestStreak = reading.longestStreak;
  if (const BookOrbitHomeSnapshot* server = model.snapshot.get()) {
    out.goalBooks = server->goalBooks;
    out.goalCompleted = reading.goalCompleted;
  }
  if (model.hasCurrentBook()) {
    const RecentBook& book = model.data.books->front();
    out.currentPath = book.path;
    out.currentTitle = book.title;
    out.currentAuthor = book.author;
    out.currentPercent = model.data.currentBookProgress;
  }
}
