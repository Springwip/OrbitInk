// "More actions" and its subpages: the full-page menus behind the reading menu (interface
// v10), in portrait. They hold every row of the drawer's tabs, grouped by what they do; the
// tabs stay for landscape, where a full-page list has too little height.
#include <GfxRenderer.h>
#include <I18n.h>
#include <SdCardFontSystem.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "EpubReaderDrawerActivity.h"
#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr StrId kGroupLabels[] = {StrId::STR_READER_GROUP_PLACE, StrId::STR_READER_GROUP_READING,
                                  StrId::STR_READER_GROUP_BOOK, StrId::STR_READER_GROUP_SHARE};

fui::Rect toUi(const Rect& rect) {
  return fui::Rect{static_cast<int16_t>(rect.x), static_cast<int16_t>(rect.y), static_cast<int16_t>(rect.width),
                   static_cast<int16_t>(rect.height)};
}
}  // namespace

bool EpubReaderDrawerActivity::menuPagesApply() const { return r3Enabled() && MenuPage::applies(renderer); }

bool EpubReaderDrawerActivity::fullPageList() const {
  if (!menuShown() || r3TextShown || r3PanelShown) return false;
  switch (state.pane) {
    case ReaderDrawerPane::Root:
    case ReaderDrawerPane::FontFamily:
    case ReaderDrawerPane::Dictionary:
    case ReaderDrawerPane::DictionaryFont:
    case ReaderDrawerPane::TtfRendering:
      return true;
    case ReaderDrawerPane::EnumOptions:
      return enumOptionRow != RowId::RuledLines;  // chosen over the live page
    default:
      return false;
  }
}

bool EpubReaderDrawerActivity::fullPage() const { return r3TextShown || fullPageList(); }

void EpubReaderDrawerActivity::loadMenuRows() {
  ReaderDrawerAvailability available;
  available.hasFootnotes = hasFootnotes;
  available.hasDictionary = hasDictionary;
  available.hasBookmarks = hasBookmarks;
  available.hasClippings = hasClippings;
  available.showReadingPaceReset = showReadingPaceReset;
  available.hasStablePageNumbers = stablePageCount > 0;
  available.globalStatsEnabled = globalStatsEnabled;
  available.bookStatsEnabled = bookStatsEnabled;
  available.hasBookOrbitSync = true;
  available.hasRecentPages = hasRecentPages;
  available.hasScalableFont = sdFontSystem.isScalableFamily(draft.sdFontFamilyName.data());
  const auto menu = makeReaderMenuPage(state.menuPage, available);
  menuRows.assign(menu.items.begin(), menu.items.begin() + menu.count);
  menuGroups = menu.groups;
  menuGroupLabels = menu.groupLabels;
}

void EpubReaderDrawerActivity::openMenuPage(const ReaderMenuPage page, const bool returning) {
  {
    RenderLock lock(*this);
    const auto slot = static_cast<size_t>(page);
    r3PanelShown = false;
    r3TextShown = false;
    r3PaneFromPanel = false;
    state.menuPage = page;
    state.pane = ReaderDrawerPane::Root;
    if (!returning) {
      menuSelected[slot] = 0;
      state.menuTopIndex[slot] = 0;
    }
    loadMenuRows();
    state.selectedIndex = static_cast<int16_t>(
        std::clamp<int>(menuSelected[slot], 0, std::max(0, static_cast<int>(menuRows.size()) - 1)));
  }
  requestUpdate();
}

// Back from a menu page or from what it opened, one step at a time.
void EpubReaderDrawerActivity::closeMenuPane() {
  if (state.pane == ReaderDrawerPane::Root) {
    if (state.menuPage == ReaderMenuPage::TextFont && state.textOptionsFromText) {
      showR3Text();
    } else if (state.menuPage == ReaderMenuPage::More || state.menuPage == ReaderMenuPage::Text) {
      showR3Panel(true);
    } else {
      openMenuPage(ReaderMenuPage::More, true);
    }
    return;
  }
  if (state.pane == ReaderDrawerPane::TtfRendering) finishTtfRenderingEdit();
  const auto parent = state.pane == ReaderDrawerPane::EnumOptions ? enumOptionReturnPane : ReaderDrawerPane::Root;
  if (parent == ReaderDrawerPane::Root) {
    if (state.menuPage == ReaderMenuPage::Text) {
      showR3Text();
    } else {
      openMenuPage(state.menuPage, true);
    }
    return;
  }
  {
    RenderLock lock(*this);
    state.pane = parent;
    state.paneTopIndex = 0;
    state.selectedIndex = 0;
    paneRows.clear();
    if (parent == ReaderDrawerPane::DictionaryFont) paneRows = {RowId::DictionaryFontFamily, RowId::DictionaryFontSize};
    if (parent == ReaderDrawerPane::TtfRendering) rebuildTtfRenderingRows();
  }
  requestUpdate();
}

int EpubReaderDrawerActivity::listCount() const {
  switch (state.pane) {
    case ReaderDrawerPane::EnumOptions:
      return static_cast<int>(enumOptionLabels.size());
    case ReaderDrawerPane::Dictionary:
      return static_cast<int>(dictionaryLabels.size());
    case ReaderDrawerPane::FontFamily:
      return static_cast<int>(fontLabels.size());
    default:
      return static_cast<int>(activeRows().size());
  }
}

int EpubReaderDrawerActivity::listTopIndex() const {
  if (state.pane != ReaderDrawerPane::Root) return state.paneTopIndex;
  return menuShown() ? state.menuTopIndex[static_cast<size_t>(state.menuPage)]
                     : state.rootTopIndex[static_cast<size_t>(state.tab)];
}

void EpubReaderDrawerActivity::setListTopIndex(const int top) {
  if (state.pane != ReaderDrawerPane::Root) {
    state.paneTopIndex = static_cast<int16_t>(top);
  } else if (menuShown()) {
    state.menuTopIndex[static_cast<size_t>(state.menuPage)] = static_cast<int8_t>(top);
  } else {
    state.rootTopIndex[static_cast<size_t>(state.tab)] = static_cast<int16_t>(top);
  }
}

// The first key after a touch only shows the focus, on the page's first row when the
// selection is on another page.
bool EpubReaderDrawerActivity::showMenuFocus() {
  if (!fullPageList() || buttonFocusActive) return false;
  const int top = listTopIndex();
  if (state.selectedIndex < top || state.selectedIndex >= top + visibleRows)
    state.selectedIndex = static_cast<int16_t>(top);
  buttonFocusActive = true;
  requestUpdate();
  return true;
}

MenuPage::List EpubReaderDrawerActivity::menuList() const {
  return MenuPage::makeList(renderer, listCount(), state.pane == ReaderDrawerPane::Root ? menuGroups : 0, 0, false,
                            menuTitle());
}

const char* EpubReaderDrawerActivity::menuTitle() const {
  if (state.pane != ReaderDrawerPane::Root) return paneTitle();
  switch (state.menuPage) {
    case ReaderMenuPage::More:
      return tr(STR_READER_MORE_ACTIONS);
    case ReaderMenuPage::Saved:
      return tr(STR_READER_SAVED);
    case ReaderMenuPage::TextFont:
      return tr(STR_READER_TEXT_OPTIONS);
    case ReaderMenuPage::PageLayout:
      return tr(STR_READER_PAGE_OPTIONS);
    case ReaderMenuPage::Maintenance:
      return tr(STR_READER_MAINTENANCE);
    case ReaderMenuPage::Sync:
      return tr(STR_SYNC_AND_TRANSFER);
    default:
      return "";
  }
}

const freeink::Icon* EpubReaderDrawerActivity::menuIcon(const RowId row) const {
  switch (row) {
    case RowId::Footnotes:
    case RowId::BookSheet:
    case RowId::PublisherPages:
      return &ORBITINK_ICON(book);
    case RowId::RecentPages:
    case RowId::SleepTimer:
    case RowId::ResetReadingPace:
      return &ORBITINK_ICON(clock);
    case RowId::GoToStablePage:
      return &ORBITINK_ICON(go_to);
    case RowId::LookupHistory:
    case RowId::BookDictionary:
    case RowId::DictionaryFont:
      return &ORBITINK_ICON(dictionary);
    case RowId::SavedPage:
    case RowId::BookmarkToggle:
    case RowId::ViewBookmarks:
    case RowId::DeleteBookmarks:
      return &ORBITINK_ICON(bookmark);
    case RowId::SaveClipping:
    case RowId::ViewClippings:
      return &ORBITINK_ICON(annotations);
    case RowId::AutoPageTurn:
    case RowId::RefreshPage:
      return &ORBITINK_ICON(refresh);
    case RowId::Controls:
    case RowId::ResetBookReaderSettings:
      return &ORBITINK_ICON(controls);
    case RowId::StatusBar:
    case RowId::RenderMode:
    case RowId::Screenshot:
    case RowId::TextAa:
    case RowId::TwoToneTextAa:
    case RowId::Images:
      return &ORBITINK_ICON(display);
    case RowId::TextFontPage:
    case RowId::TtfRendering:
    case RowId::PublisherFonts:
    case RowId::CharacterSpacing:
    case RowId::Spacing:
    case RowId::DictionaryFontFamily:
    case RowId::DictionaryFontSize:
      return &ORBITINK_ICON(font);
    case RowId::ReadingStats:
    case RowId::TrackBookStats:
    case RowId::DeleteStats:
      return &ORBITINK_ICON(stats);
    case RowId::ToggleCompleted:
      return &ORBITINK_ICON(finished);
    case RowId::MaintenancePage:
    case RowId::DeleteCache:
      return &ORBITINK_ICON(storage);
    case RowId::DisplayQr:
      return &ORBITINK_ICON(web);
    case RowId::SyncPage:
    case RowId::SyncProgress:
    case RowId::NearbyPositionSync:
      return &ORBITINK_ICON(sync);
    case RowId::BookOrbitSync:
      return &ORBITINK_ICON(bookorbit);
    case RowId::SendNearbyBook:
      return &ORBITINK_ICON(transfer);
    case RowId::Focus:
    case RowId::GuideDots:
      return &ORBITINK_ICON(reading);
    case RowId::IndexingMethod:
      return &ORBITINK_ICON(list);
    case RowId::BookWordHoldAction:
      return &ORBITINK_ICON(touch);
    case RowId::Orientation:
    case RowId::PageLayoutPage:
    case RowId::RuledLines:
    case RowId::Margins:
    case RowId::Hyphenation:
    case RowId::EmbeddedStyle:
    case RowId::ExtraSpacing:
    case RowId::ForceIndents:
      return &ORBITINK_ICON(layout);
    default:
      return nullptr;
  }
}

void EpubReaderDrawerActivity::buildMenuPage(UiApp::ScreenType& screen) {
  drawerHandleRect = {};
  renderer.fillRect(0, 0, renderer.getScreenWidth(), renderer.getScreenHeight(), false);
  MenuPage::drawHeader(renderer, menuTitle());
  screen.frame().hit(toUi(MenuPage::backRect()), ACTION_BACK, 0, fui::InputTouch);

  const auto list = menuList();
  const int top = MenuPage::clampFirst(list, listTopIndex());
  setListTopIndex(top);
  visibleRows = MenuPage::visibleRows(list, top);
  const int last = std::min(top + visibleRows, list.count);
  // The choice in force, for the lists of values.
  int active = -1;
  const std::vector<std::string>* choices = nullptr;
  if (state.pane == ReaderDrawerPane::EnumOptions) {
    choices = &enumOptionLabels;
    active = enumOptionSelectedIndex;
  } else if (state.pane == ReaderDrawerPane::Dictionary) {
    choices = &dictionaryLabels;
    const auto it = std::find(dictionaryPaths.begin(), dictionaryPaths.end(), bookDictionaryPath);
    if (it != dictionaryPaths.end()) active = static_cast<int>(std::distance(dictionaryPaths.begin(), it));
  } else if (state.pane == ReaderDrawerPane::FontFamily) {
    choices = &fontLabels;
    active = currentFontSelectionIndex();
  }
  int group = 0;
  for (int i = 0; i < top; ++i) group += list.startsGroup(i) ? 1 : 0;
  char value[64];
  for (int i = top; i < last; ++i) {
    const Rect rect = MenuPage::rowRect(renderer, list, top, i);
    if (list.startsGroup(i))
      MenuPage::drawGroup(renderer, rect, I18N.get(kGroupLabels[menuGroupLabels[static_cast<size_t>(group++)]]));
    MenuPage::Row item;
    if (choices) {
      item.label = (*choices)[static_cast<size_t>(i)].c_str();
      if (i == active) item.value = tr(STR_OPTION_ACTIVE);
    } else {
      const RowId row = activeRows()[static_cast<size_t>(i)];
      value[0] = '\0';
      item.label = rowLabel(row);
      item.icon = menuIcon(row);
      item.strongValue = false;
      if (rowIsToggle(row)) {
        item.value = rowToggleValue(row) ? tr(STR_ON) : tr(STR_OFF);
        item.chevron = false;
      } else {
        item.value = rowValue(row, value, sizeof(value));
      }
    }
    MenuPage::drawRow(renderer, rect, item,
                      isReaderDrawerRowFocused(buttonFocusActive, state.selectedIndex, static_cast<int16_t>(i)));
    screen.frame().hit(toUi(rect), ACTION_ROW, static_cast<int16_t>(i), fui::InputTouch);
  }
  MenuPage::drawRail(renderer, list, top);
}
