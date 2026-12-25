#include "BookOrbitHomeCovers.h"

#include <BookOrbitCredentialStore.h>
#include <Logging.h>
#include <Memory.h>

#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"

namespace BookOrbitHomeCovers {

const BookOrbitHomeShelfSource& shelfSource(const BookOrbitHomePages::Config& config, const uint8_t shelf) {
  if (shelf < BookOrbitHomePages::kMaxShelves) return config.shelves[shelf];
  return BOOKORBIT_STORE.getHomeShelf(shelf == BookOrbitHomePages::kDefaultTopShelf ? 0 : 1);
}

BookOrbitHomeTile slotTile(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomePages::Config& config,
                           const BookOrbitHomePages::Page& page, const int slot) {
  const BookOrbitHomePages::Slot cells = BookOrbitHomePages::slotAt(config, page.layout, slot);
  BookOrbitHomeTile tile{BookOrbitHomeLayout::slotRect(grid, cells), cells.columns, cells.rows};
  tile.editorial = grid.editorial;
  tile.focus = grid.focus;
  tile.focusList = grid.focusList;
  tile.focusLong = grid.focusLong;
  if (page.widgets[slot] == BookOrbitHomePages::Widget::Shelf) tile.shelf = &shelfSource(config, page.shelves[slot]);
  return tile;
}

void addPage(const BookOrbitHomeLayout::Grid& grid, const BookOrbitHomePages::Config& config,
             const BookOrbitHomePages::Page& page, BookOrbitHomeStore::CoverPlan& plan) {
  for (int slot = 0; slot < BookOrbitHomePages::slotCount(config, page.layout); slot++) {
    const BookOrbitHomeWidget* widget = BookOrbitHomeWidgets::find(page.widgets[slot]);
    if (widget != nullptr) widget->addCovers(grid, slotTile(grid, config, page, slot), plan);
  }
}

void forSync(const GfxRenderer& renderer, const bool trackedStats, BookOrbitHomeStore::CoverPlan& out) {
  out.clear();
  // About 1 KB, beside the TLS session on the loop task's stack.
  auto config = makeUniqueNoThrow<BookOrbitHomePages::Config>();
  if (!config) {
    LOG_ERR("HOME", "Cannot allocate the Home pages (%u bytes)", static_cast<unsigned>(sizeof(*config)));
    return;
  }
  BookOrbitHomePages::clear(*config);
  // The badge and the highlight of the day only choose between widgets without covers.
  BookOrbitHomePages::DefaultInputs inputs;
  inputs.stats = trackedStats;
  const BookOrbitHomeLayout::Grid grid = BookOrbitHomeLayout::grid(renderer);
  const BookOrbitHomeLayout::Grid editorial =
      BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Essentials);
  const BookOrbitHomeLayout::Grid focus = BookOrbitHomeLayout::grid(renderer, BookOrbitHomePages::Layout::Focus);
  for (int page = 0; page < config->pageCount; page++) {
    // A Library page shows once there is a snapshot, which the sync writes; a Stats page
    // needs tracked reading (BookOrbitHomeUi::pageShown()).
    if (config->pages[page].origin == BookOrbitHomePages::Template::Stats && !trackedStats) continue;
    const BookOrbitHomePages::Page shown = BookOrbitHomePages::shownPage(*config, page, inputs);
    const BookOrbitHomeLayout::Grid& used = shown.layout == BookOrbitHomePages::Layout::Essentials ? editorial
                                            : shown.layout == BookOrbitHomePages::Layout::Focus    ? focus
                                                                                                   : grid;
    addPage(used, *config, shown, out);
  }
}

}  // namespace BookOrbitHomeCovers
