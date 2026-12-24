#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

enum class EpubReaderMenuAction : uint8_t {
  SELECT_CHAPTER,
  FOOTNOTES,
  GO_TO_PERCENT,
  GO_TO_STABLE_PAGE,
  AUTO_PAGE_TURN,
  ROTATE_SCREEN,
  SCREENSHOT,
  DISPLAY_QR,
  GO_HOME,
  SYNC,
  BOOKORBIT_SYNC,  // this fork's provider, alongside upstream's KOReader SYNC
  NEARBY_POSITION_SYNC,
  SEND_NEARBY_BOOK,
  DELETE_STATS,
  DELETE_CACHE,
  RESET_READING_PACE,
  READING_STATS,
  TOGGLE_BOOK_STATS_TRACKING,
  TOGGLE_COMPLETED,
  READER_OPTIONS,
  CONTROLS_OPTIONS,
  BOOKMARK_TOGGLE,
  VIEW_BOOKMARKS,
  DELETE_BOOKMARKS,
  SAVE_CLIPPING,
  VIEW_CLIPPINGS,
  LOOKUP,
  LOOKUP_HISTORY,
  SET_BOOK_DICTIONARY,
  STATUS_BAR_SETTINGS,
  RESET_BOOK_READER_SETTINGS,
  REFRESH_SCREEN,    // R3 reading panel: a clean refresh of the page
  OPEN_LIGHT_PANEL,  // R3 reading panel: the frontlight panel over the page
  SWITCH_BOOK,       // reading menu: In progress over the reader, to open another book
  RECENT_PAGES,      // the places last read in this book (Matcha Reader)
  BOOK_SHEET,        // more actions: leave the page for the book's sheet
};

enum class ReaderDrawerTab : uint8_t { Font = 0, Layout = 1, More = 2, Location = 3, Settings = 4, Count };

constexpr size_t READER_DRAWER_TAB_COUNT = static_cast<size_t>(ReaderDrawerTab::Count);
constexpr ReaderDrawerTab adjacentReaderDrawerTab(const ReaderDrawerTab tab, const bool forward) {
  const size_t current = static_cast<size_t>(tab);
  return static_cast<ReaderDrawerTab>((current + (forward ? 1 : READER_DRAWER_TAB_COUNT - 1)) %
                                      READER_DRAWER_TAB_COUNT);
}
constexpr uint16_t READER_AUTO_PAGE_TURN_MIN_SECONDS = 5;
constexpr uint16_t READER_AUTO_PAGE_TURN_MAX_SECONDS = 120;

enum class ReaderDrawerPane : uint8_t {
  Root = 0,
  ReaderFont,
  FontFamily,
  Spacing,
  Margins,
  Chapters,
  Percent,
  StablePage,
  AutoPageTurn,
  Dictionary,
  DictionaryFont,
  EnumOptions,
  TtfRendering,
  CharacterSpacing,
};

enum class ReaderButtonSliderInput : uint8_t { Next, Previous, Confirm, Back };
enum class ReaderButtonSliderAction : uint8_t { None, Increase, Decrease, LeavePane };

struct ReaderButtonSliderState {
  uint8_t focus = 0;
  bool editing = false;
};

constexpr ReaderButtonSliderAction readerButtonSliderInput(ReaderButtonSliderState& state,
                                                           const ReaderButtonSliderInput input) {
  if (input == ReaderButtonSliderInput::Back) {
    if (state.editing) {
      state.editing = false;
      return ReaderButtonSliderAction::None;
    }
    return ReaderButtonSliderAction::LeavePane;
  }
  if (input == ReaderButtonSliderInput::Confirm) {
    state.editing = !state.editing;
    return ReaderButtonSliderAction::None;
  }
  if (state.editing) {
    return input == ReaderButtonSliderInput::Next ? ReaderButtonSliderAction::Increase
                                                  : ReaderButtonSliderAction::Decrease;
  }
  state.focus = input == ReaderButtonSliderInput::Next ? 1 : 0;
  return ReaderButtonSliderAction::None;
}

enum class ReaderDrawerCatalogItem : uint8_t {
  ReaderFont,
  TtfRendering,
  DictionaryFont,
  Spacing,
  TextAa,
  TwoToneTextAa,
  TextDarkness,
  Focus,
  GuideDots,
  RuledLines,
  Margins,
  Orientation,
  Alignment,
  Hyphenation,
  PublisherPages,
  ExtraSpacing,
  ForceIndents,
  EmbeddedStyle,
  PublisherFonts,
  Images,
  SelectChapter,
  GoToPercent,
  GoToStablePage,
  BookmarkToggle,
  ViewBookmarks,
  Screenshot,
  DisplayQr,
  Footnotes,
  Lookup,
  LookupHistory,
  SaveClipping,
  ViewClippings,
  DeleteBookmarks,
  StatusBar,
  BookDictionary,
  RenderMode,
  IndexingMethod,
  ToggleCompleted,
  Controls,
  ResetReadingPace,
  DeleteCache,
  DeleteStats,
  AutoPageTurn,
  FontFamily,
  FontSize,
  CharacterSpacing,
  DictionaryFontFamily,
  DictionaryFontSize,
  TtfHinting,
  TtfRaster,
  TtfInterpreter,
  TtfWeight,
  TtfSlant,
  TtfStemDarkening,
  TtfReset,
  ResetBookReaderSettings,
  ReadingStats,
  TrackBookStats,
  SyncProgress,
  NearbyPositionSync,
  SendNearbyBook,
  BookWordHoldAction,
  BookOrbitSync,  // this fork's provider, alongside upstream's KOReader SyncProgress
  SleepTimer,     // OrbitInk Next: sleep after N minutes or at the end of the chapter
  RecentPages,    // the places last read in this book, newest first
  // Full-page menus only (ReaderMenuPage): a page of its own, or an action the tabs never had.
  SavedPage,
  TextFontPage,
  PageLayoutPage,
  MaintenancePage,
  SyncPage,
  RefreshPage,
  BookSheet,
};

struct ReaderDrawerAvailability {
  bool hasFootnotes = false;
  bool hasDictionary = false;
  bool hasBookmarks = false;
  bool hasClippings = false;
  bool showReadingPaceReset = false;
  bool hasStablePageNumbers = false;
  bool buttonDevice = false;
  bool globalStatsEnabled = true;
  bool bookStatsEnabled = true;
  // This fork's sync providers. The defaults are upstream's catalog, so the model's
  // tests keep describing it; the reader drawer sets both from the build.
  bool hasKOReaderSync = true;
  bool hasBookOrbitSync = false;
  // At least one place read before the page on screen (RecentPages).
  bool hasRecentPages = false;
  // The reading font is a scalable file: it has rendering options.
  bool hasScalableFont = false;
};

struct ReaderDrawerTabCatalog {
  std::array<ReaderDrawerCatalogItem, 13> items{};
  uint8_t count = 0;

  constexpr void add(const ReaderDrawerCatalogItem item) { items[count++] = item; }
};

using ReaderDrawerCatalog = std::array<ReaderDrawerTabCatalog, READER_DRAWER_TAB_COUNT>;

constexpr ReaderDrawerCatalog makeReaderDrawerCatalog(const ReaderDrawerAvailability available) {
  ReaderDrawerCatalog catalog{};
  auto& font = catalog[static_cast<size_t>(ReaderDrawerTab::Font)];
  font.add(ReaderDrawerCatalogItem::ReaderFont);
  font.add(ReaderDrawerCatalogItem::PublisherFonts);
  font.add(ReaderDrawerCatalogItem::DictionaryFont);
  font.add(ReaderDrawerCatalogItem::Spacing);
  font.add(ReaderDrawerCatalogItem::TextAa);
#if FREEINK_DEVICE_EEGO_A4
  font.add(ReaderDrawerCatalogItem::TwoToneTextAa);
#endif
  font.add(ReaderDrawerCatalogItem::TextDarkness);
  font.add(ReaderDrawerCatalogItem::Focus);
  font.add(ReaderDrawerCatalogItem::GuideDots);
  font.add(ReaderDrawerCatalogItem::RuledLines);

  auto& layout = catalog[static_cast<size_t>(ReaderDrawerTab::Layout)];
  layout.add(ReaderDrawerCatalogItem::Margins);
  layout.add(ReaderDrawerCatalogItem::Orientation);
  layout.add(ReaderDrawerCatalogItem::Alignment);
  layout.add(ReaderDrawerCatalogItem::Images);
  layout.add(ReaderDrawerCatalogItem::Hyphenation);
  layout.add(ReaderDrawerCatalogItem::PublisherPages);
  layout.add(ReaderDrawerCatalogItem::ExtraSpacing);
  layout.add(ReaderDrawerCatalogItem::ForceIndents);
  layout.add(ReaderDrawerCatalogItem::EmbeddedStyle);

  auto& more = catalog[static_cast<size_t>(ReaderDrawerTab::More)];
  if (available.hasDictionary) {
    more.add(ReaderDrawerCatalogItem::Lookup);
    more.add(ReaderDrawerCatalogItem::LookupHistory);
  }
  more.add(ReaderDrawerCatalogItem::SelectChapter);
  more.add(ReaderDrawerCatalogItem::GoToPercent);
  if (available.hasStablePageNumbers) more.add(ReaderDrawerCatalogItem::GoToStablePage);
  if (available.hasRecentPages) more.add(ReaderDrawerCatalogItem::RecentPages);
  more.add(ReaderDrawerCatalogItem::AutoPageTurn);
  more.add(ReaderDrawerCatalogItem::SleepTimer);
  if (available.buttonDevice && available.globalStatsEnabled && available.bookStatsEnabled)
    more.add(ReaderDrawerCatalogItem::ReadingStats);
  if (available.hasFootnotes) more.add(ReaderDrawerCatalogItem::Footnotes);

  auto& location = catalog[static_cast<size_t>(ReaderDrawerTab::Location)];
  location.add(ReaderDrawerCatalogItem::BookmarkToggle);
  if (available.hasBookmarks) {
    location.add(ReaderDrawerCatalogItem::ViewBookmarks);
    location.add(ReaderDrawerCatalogItem::DeleteBookmarks);
  }
  location.add(ReaderDrawerCatalogItem::SaveClipping);
  if (available.hasClippings) location.add(ReaderDrawerCatalogItem::ViewClippings);
  if (available.buttonDevice) {
    if (available.hasBookOrbitSync) location.add(ReaderDrawerCatalogItem::BookOrbitSync);
    if (available.hasKOReaderSync) location.add(ReaderDrawerCatalogItem::SyncProgress);
    location.add(ReaderDrawerCatalogItem::NearbyPositionSync);
    location.add(ReaderDrawerCatalogItem::SendNearbyBook);
  }
  location.add(ReaderDrawerCatalogItem::Screenshot);
  location.add(ReaderDrawerCatalogItem::DisplayQr);

  auto& settings = catalog[static_cast<size_t>(ReaderDrawerTab::Settings)];
  settings.add(ReaderDrawerCatalogItem::StatusBar);
  settings.add(ReaderDrawerCatalogItem::Controls);
  if (!available.buttonDevice) settings.add(ReaderDrawerCatalogItem::BookWordHoldAction);
  settings.add(ReaderDrawerCatalogItem::BookDictionary);
  settings.add(ReaderDrawerCatalogItem::RenderMode);
  settings.add(ReaderDrawerCatalogItem::IndexingMethod);
  settings.add(ReaderDrawerCatalogItem::ToggleCompleted);
  if (available.globalStatsEnabled) settings.add(ReaderDrawerCatalogItem::TrackBookStats);
  if (available.showReadingPaceReset) settings.add(ReaderDrawerCatalogItem::ResetReadingPace);
  settings.add(ReaderDrawerCatalogItem::DeleteCache);
  if (available.globalStatsEnabled && available.bookStatsEnabled) settings.add(ReaderDrawerCatalogItem::DeleteStats);
  settings.add(ReaderDrawerCatalogItem::ResetBookReaderSettings);
  return catalog;
}

// The full-page menus of the OrbitInk reading menu in portrait: "More actions", its five
// subpages and the Text page. The tabs above hold the same settings and stay for landscape.
enum class ReaderMenuPage : uint8_t { None = 0, More, Saved, TextFont, PageLayout, Maintenance, Sync, Text, Count };
constexpr size_t READER_MENU_PAGE_COUNT = static_cast<size_t>(ReaderMenuPage::Count);

struct ReaderMenuPageCatalog {
  static constexpr size_t MAX_GROUPS = 4;
  std::array<ReaderDrawerCatalogItem, 24> items{};
  uint8_t count = 0;
  // Bit i: item i opens a group. The groups keep their order: place, reading, book, share.
  uint32_t groups = 0;
  std::array<uint8_t, MAX_GROUPS> groupLabels{};
  uint8_t groupCount = 0;

  constexpr void add(const ReaderDrawerCatalogItem item) { items[count++] = item; }
  constexpr void startGroup(const uint8_t label) {
    groups |= uint32_t{1} << count;
    groupLabels[groupCount++] = label;
  }
};

constexpr ReaderMenuPageCatalog makeReaderMenuPage(const ReaderMenuPage page,
                                                   const ReaderDrawerAvailability available) {
  using Item = ReaderDrawerCatalogItem;
  ReaderMenuPageCatalog menu{};
  const bool stats = available.globalStatsEnabled && available.bookStatsEnabled;
  switch (page) {
    case ReaderMenuPage::More:
      menu.startGroup(0);
      if (available.hasFootnotes) menu.add(Item::Footnotes);
      if (available.hasRecentPages) menu.add(Item::RecentPages);
      if (available.hasStablePageNumbers) menu.add(Item::GoToStablePage);
      if (available.hasDictionary) menu.add(Item::LookupHistory);
      menu.add(Item::SavedPage);
      menu.startGroup(1);
      menu.add(Item::AutoPageTurn);
      menu.add(Item::Orientation);
      menu.add(Item::SleepTimer);
      menu.add(Item::StatusBar);
      menu.add(Item::Controls);
      menu.add(Item::RefreshPage);
      menu.add(Item::TextFontPage);
      menu.add(Item::PageLayoutPage);
      menu.startGroup(2);
      menu.add(Item::BookSheet);
      if (stats) menu.add(Item::ReadingStats);
      menu.add(Item::ToggleCompleted);
      menu.add(Item::RenderMode);
      menu.add(Item::BookDictionary);
      menu.add(Item::MaintenancePage);
      menu.startGroup(3);
      menu.add(Item::Screenshot);
      menu.add(Item::DisplayQr);
      menu.add(Item::SyncPage);
      break;
    case ReaderMenuPage::Saved:
      menu.add(Item::BookmarkToggle);
      menu.add(Item::ViewBookmarks);
      if (available.hasBookmarks) menu.add(Item::DeleteBookmarks);
      menu.add(Item::SaveClipping);
      menu.add(Item::ViewClippings);
      break;
    case ReaderMenuPage::TextFont:
      if (available.hasScalableFont) menu.add(Item::TtfRendering);
      menu.add(Item::PublisherFonts);
      menu.add(Item::DictionaryFont);
      menu.add(Item::CharacterSpacing);
      menu.add(Item::Spacing);
      menu.add(Item::TextAa);
#if FREEINK_DEVICE_EEGO_A4
      menu.add(Item::TwoToneTextAa);
#endif
      menu.add(Item::Focus);
      menu.add(Item::GuideDots);
      menu.add(Item::RuledLines);
      break;
    case ReaderMenuPage::PageLayout:
      menu.add(Item::Margins);
      menu.add(Item::Hyphenation);
      menu.add(Item::EmbeddedStyle);
      menu.add(Item::Images);
      menu.add(Item::ExtraSpacing);
      menu.add(Item::ForceIndents);
      menu.add(Item::PublisherPages);
      break;
    case ReaderMenuPage::Maintenance:
      if (available.showReadingPaceReset) menu.add(Item::ResetReadingPace);
      menu.add(Item::DeleteCache);
      if (available.globalStatsEnabled) menu.add(Item::TrackBookStats);
      if (stats) menu.add(Item::DeleteStats);
      menu.add(Item::ResetBookReaderSettings);
      menu.add(Item::IndexingMethod);
      menu.add(Item::BookWordHoldAction);
      break;
    case ReaderMenuPage::Sync:
      if (available.hasBookOrbitSync) menu.add(Item::BookOrbitSync);
      if (available.hasKOReaderSync) menu.add(Item::SyncProgress);
      menu.add(Item::NearbyPositionSync);
      menu.add(Item::SendNearbyBook);
      break;
    case ReaderMenuPage::None:
    case ReaderMenuPage::Text:
    case ReaderMenuPage::Count:
      break;
  }
  return menu;
}

constexpr bool readerDrawerStepChangesSettings(const ReaderDrawerPane pane) {
  return pane == ReaderDrawerPane::CharacterSpacing || pane == ReaderDrawerPane::Spacing ||
         pane == ReaderDrawerPane::Margins || pane == ReaderDrawerPane::AutoPageTurn;
}

constexpr bool readerDrawerPreviewsEnum(const ReaderDrawerCatalogItem row) {
  return row == ReaderDrawerCatalogItem::FontSize || row == ReaderDrawerCatalogItem::Alignment ||
         row == ReaderDrawerCatalogItem::RuledLines;
}

constexpr bool readerDrawerSliderPreviewsText(const ReaderDrawerPane pane) {
  return pane == ReaderDrawerPane::CharacterSpacing || pane == ReaderDrawerPane::Spacing ||
         pane == ReaderDrawerPane::Margins;
}

constexpr bool shouldRenderReaderDrawerAntiAliasing(const bool previewRendered, const bool textAntiAliasing,
                                                    const bool foregroundBlack) {
  return previewRendered && textAntiAliasing && foregroundBlack;
}

// Panes with more vertical content than a single control row: Spacing/Margins place
// two annotated sliders, and Percent/StablePage place a 4-row numeric keypad. Keep
// their extra landscape height separate from the compact list panes.
constexpr bool readerDrawerNeedsTallLandscapeSheet(const ReaderDrawerPane pane) {
  return readerDrawerSliderPreviewsText(pane) || pane == ReaderDrawerPane::Percent ||
         pane == ReaderDrawerPane::StablePage;
}

constexpr bool readerDrawerNeedsExternalBackdrop(const bool previewDirty, const bool previewModelValid,
                                                 const bool activeFontChanged) {
  return !previewDirty || (!previewModelValid && !activeFontChanged);
}

constexpr bool isReaderDrawerRowFocused(const bool buttonFocusActive, const int16_t selectedIndex,
                                        const int16_t rowIndex) {
  return buttonFocusActive && selectedIndex == rowIndex;
}

constexpr int16_t readerDrawerFocusedWindowIndex(const bool buttonFocusActive, const int16_t selectedIndex,
                                                 const int16_t topIndex) {
  return buttonFocusActive ? static_cast<int16_t>(selectedIndex - topIndex) : -1;
}

constexpr int readerDrawerVisibleRows(const int16_t listHeight, const int16_t rowHeight, const int16_t rowGap) {
  return rowHeight + rowGap > 0 ? (listHeight + rowGap) / (rowHeight + rowGap) : 1;
}

constexpr int16_t readerDrawerListHeightForRows(const int rows, const int16_t rowHeight, const int16_t rowGap) {
  if (rows <= 0) return 0;
  return static_cast<int16_t>(rows * rowHeight + (rows - 1) * rowGap);
}

struct ReaderDrawerState {
  ReaderDrawerTab tab = ReaderDrawerTab::Font;
  ReaderDrawerPane pane = ReaderDrawerPane::Root;
  int16_t selectedIndex = 0;
  std::array<int16_t, READER_DRAWER_TAB_COUNT> rootTopIndex{};
  int16_t paneTopIndex = 0;
  int16_t pendingFontIndex = -1;
  // The full-page menu under the pane (None: the panel or the tabs) and where each is scrolled.
  ReaderMenuPage menuPage = ReaderMenuPage::None;
  bool textOptionsFromText = false;  // "Text options" goes back to the Text page
  std::array<int8_t, READER_MENU_PAGE_COUNT> menuTopIndex{};
};

inline ReaderDrawerState initialReaderDrawerState(const bool hasTouchHardware) {
  ReaderDrawerState state;
  state.tab = hasTouchHardware ? ReaderDrawerTab::Font : ReaderDrawerTab::More;
  return state;
}

inline void restoreReaderDrawerScroll(ReaderDrawerState& state, const int16_t scrollPosition) {
  if (state.pane == ReaderDrawerPane::Root) {
    state.rootTopIndex[static_cast<size_t>(state.tab)] = scrollPosition;
  } else {
    state.paneTopIndex = scrollPosition;
  }
}

struct ReaderSettingsDraft {
  uint8_t fontFamily = 0;
  uint8_t readerFontPointSize = 0;
  std::array<char, 64> sdFontFamilyName{};
  uint8_t lineHeightPercent = 0;
  uint8_t wordSpacing = 0;
  uint8_t characterSpacing = 5;
  uint8_t screenMarginVertical = 0;
  uint8_t screenMarginHorizontal = 0;
  uint8_t orientation = 0;
  uint8_t paragraphAlignment = 0;
  uint8_t textAntiAliasing = 0;
  uint8_t twoToneTextAA = 0;
  uint8_t textDarkness = 0;
  uint8_t ruledLines = 0;
  uint8_t focusReadingEnabled = 0;
  uint8_t guideReadingEnabled = 0;
  uint8_t hyphenationEnabled = 0;
  uint8_t publisherPageNumbers = 0;
  uint8_t extraParagraphSpacing = 0;
  uint8_t forceParagraphIndents = 0;
  uint8_t embeddedStyle = 0;
  uint8_t publisherFonts = 0;
  uint8_t imageRendering = 0;
  uint8_t imageGrayscale = 1;
  uint8_t epubRenderMode = 0;
  uint8_t indexingMethod = 0;
};

inline void restoreReaderDraftFont(ReaderSettingsDraft& draft, const ReaderSettingsDraft& lastGood) {
  draft.fontFamily = lastGood.fontFamily;
  draft.readerFontPointSize = lastGood.readerFontPointSize;
  draft.sdFontFamilyName = lastGood.sdFontFamilyName;
}

enum class ReaderSettingsChangeMask : uint8_t {
  None = 0,
  Preview = 1 << 0,
  Relayout = 1 << 1,
  Orientation = 1 << 2,
  NonLayout = 1 << 3,
};

constexpr ReaderSettingsChangeMask operator|(const ReaderSettingsChangeMask left,
                                             const ReaderSettingsChangeMask right) {
  return static_cast<ReaderSettingsChangeMask>(static_cast<uint8_t>(left) | static_cast<uint8_t>(right));
}

constexpr bool hasReaderSettingsChange(const ReaderSettingsChangeMask mask, const ReaderSettingsChangeMask change) {
  return (static_cast<uint8_t>(mask) & static_cast<uint8_t>(change)) != 0;
}
