#pragma once

#include <AppCapabilities.h>
#include <Epub.h>
#include <FontCacheManager.h>
#include <FreeInkUIGfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "EpubReaderMenuModel.h"
#include "TouchReaderPreviewModel.h"
#include "TtfRenderProfileStore.h"
#include "activities/Activity.h"
#include "components/MenuPage.h"
#include "components/OptionPopup.h"
#include "components/RedrawTouchQueue.h"
#include "components/UiAppSizes.h"
#include "util/ButtonNavigator.h"

class EpubReaderDrawerActivity final : public Activity {
 public:
#ifdef SIMULATOR
  friend struct SliderOrientationSmokeTest;
  friend struct ClippingSelectionSmokeTest;
#endif
  using SaveSettingsCallback = void (*)(void* ctx);
  using SaveGlobalSettingsCallback = void (*)(void* ctx);
  using GlobalSettingsEditCallback = void (*)(void* ctx);
  using DictionaryFontChangedCallback = void (*)(void* ctx, const char* familyName, uint8_t pointSize);

  explicit EpubReaderDrawerActivity(
      GfxRenderer& renderer, MappedInputManager& mappedInput, std::shared_ptr<Epub> epub,
      const EpubReaderPreviewModel* previewModel, float bookProgressPercent, uint32_t chapterPage,
      uint32_t chapterPageCount, bool chapterPageCountEstimated, bool hasFootnotes, bool hasDictionary,
      bool hasBookmarks, bool hasClippings, bool isCurrentPageBookmarked, bool isBookCompleted,
      bool showReadingPaceReset, bool globalStatsEnabled, bool bookStatsEnabled, uint32_t stableCurrentPage,
      uint32_t stablePageCount, uint16_t autoPageTurnIntervalSeconds, bool automaticPageTurnActive,
      SaveSettingsCallback saveReaderSettingsCallback = nullptr, void* saveReaderSettingsContext = nullptr,
      SaveGlobalSettingsCallback saveGlobalSettingsCallback = nullptr, void* saveGlobalSettingsContext = nullptr,
      GlobalSettingsEditCallback beginGlobalSettingsEditCallback = nullptr,
      void* beginGlobalSettingsEditContext = nullptr,
      GlobalSettingsEditCallback endGlobalSettingsEditCallback = nullptr, void* endGlobalSettingsEditContext = nullptr,
      const char* dictionaryFontFamilyName = nullptr, uint8_t dictionaryFontPointSize = 0,
      bool hasDictionaryFontOverride = false, DictionaryFontChangedCallback dictionaryFontChangedCallback = nullptr,
      void* dictionaryFontChangedContext = nullptr, ReaderDrawerState initialState = initialReaderDrawerState(true),
      std::unique_ptr<EpubReaderPreviewModel> ownedPreviewModel = nullptr);

  // Before the drawer opens: whether the More tab lists "Recent pages".
  void setHasRecentPages(const bool available) { hasRecentPages = available; }

  using SaveBookWordHoldAction = bool (*)(void* ctx, uint8_t action);
  // Uses the reader settings context supplied to the constructor.
  void setBookWordHoldAction(uint8_t action, SaveBookWordHoldAction save) {
    bookWordHoldAction = action;
    saveBookWordHoldAction = save;
  }

  // Button menu only: shown under the book title. Set before the activity starts.
  void setChapterTitle(std::string title) { chapterTitle = std::move(title); }
  // True when the OrbitInk reader menu (top bar + action grid) replaces the classic drawer.
  static bool r3Enabled();
  using PublisherBodyFontProbe = uint32_t (*)(void* context);
  void setPublisherBodyFontProbe(PublisherBodyFontProbe probe, void* context) {
    publisherBodyFontProbe = probe;
    publisherBodyFontContext = context;
  }

#ifdef SIMULATOR
  friend struct ReaderDrawerLayoutSmokeTest;
  freeink::ui::Rect simulatorHandleRect() const { return drawerHandleRect; }
  const ReaderDrawerState& simulatorState() const { return state; }
  bool simulatorFocusedRowVisible() const {
    return buttonFocusActive && state.selectedIndex >= activeTopIndex() &&
           state.selectedIndex < activeTopIndex() + visibleRows;
  }
  // Centre of a row's published touch target, so smoke taps follow each device's row pitch.
  bool simulatorRowCenter(const ReaderDrawerCatalogItem row, int& x, int& y) const {
    const auto& rows = activeRows();
    const auto it = std::find(rows.begin(), rows.end(), row);
    if (it == rows.end()) return false;
    const auto index = static_cast<int16_t>(std::distance(rows.begin(), it));
    const int16_t probeX = static_cast<int16_t>(app.device().width / 2);
    for (int16_t probeY = 0; probeY < app.device().height; ++probeY) {
      freeink::ui::Interaction hit;
      if (app.hitPublished(probeX, probeY, ACTION_ROW, hit) && hit.value == index) {
        x = hit.rect.x + hit.rect.width / 2;
        y = hit.rect.y + hit.rect.height / 2;
        return true;
      }
    }
    return false;
  }
#endif
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return true; }
  bool allowFrontlightPanelGesture() const override { return false; }
  // A dirty preview can rebuild the page area itself; after a TTF ID change,
  // an unavailable text snapshot is replaced with a safe blank background.
  bool requiresFreshBackdrop() const override {
    if (fullPage()) return false;  // nothing of the page shows behind a full-page menu
    return readerDrawerNeedsExternalBackdrop(previewDirty, previewModel && previewModel->valid(),
                                             previewFontMetricsChanged);
  }
  bool allowPowerAsConfirmInReaderMode() const override { return true; }
  bool allowGlobalHomeGesture() const override { return true; }
  // Route the touch-screen edge swipe through loop() so it can go Home while
  // preserving the capacitive Home key's existing drawer-back behavior.
  bool allowGlobalHomeSwipeGesture() const override { return false; }
  bool handleHomeGesture() override;

 private:
  using RowId = ReaderDrawerCatalogItem;

  using UiApp = DenseUiApp;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;
  static constexpr freeink::ui::ActionId ACTION_TAB = 2;
  static constexpr freeink::ui::ActionId ACTION_DISMISS = 3;
  static constexpr freeink::ui::ActionId ACTION_BACK = 4;
  static constexpr freeink::ui::ActionId ACTION_SLIDER = 5;
  static constexpr freeink::ui::ActionId ACTION_STEP = 6;
  static constexpr freeink::ui::ActionId ACTION_CONFIRM = 7;
  // 8 and 9 are taken by the dual-slider panes' second control (ACTION_SLIDER + 3,
  // ACTION_STEP + 3); the keypad grid's digit/dot/OK keys share one action.
  static constexpr freeink::ui::ActionId ACTION_KEYPAD_KEY = 10;
  static constexpr freeink::ui::ActionId ACTION_KEYPAD_BACKSPACE = 11;
  // R3 05-reader panel (EpubReaderDrawerR3.cpp): value is the R3Action.
  static constexpr freeink::ui::ActionId ACTION_R3 = 12;
  static constexpr size_t WINDOW_SIZE = 20;

  std::shared_ptr<Epub> epub;
  const EpubReaderPreviewModel* previewModel = nullptr;
  // Button devices own their bounded sample paragraph while the menu is open.
  // Touch devices use the reader's current-page preview instead.
  std::unique_ptr<EpubReaderPreviewModel> ownedPreviewModel;
  bool previewUnavailable = false;
  // Centipercent (0-10000, hundredths of a percent) so the keypad can type a decimal
  // destination; 1.00% is 100 here.
  int percent = 0;
  uint32_t stablePage = 0;
  uint32_t stablePageCount = 0;
  // The value each pane opened with (set once in the constructor), restored by
  // resetKeypadEntry() so backspacing everything or leaving and reopening the pane
  // shows the book's actual position again rather than an abandoned typed value.
  const int percentSeed = 0;
  const uint32_t chapterPage = 0;
  const uint32_t chapterPageCount = 0;
  const bool chapterPageCountEstimated = false;
  const uint32_t stablePageSeed = 0;
  std::string chapterTitle;
  uint32_t publisherBodyFontFamily = 0;
  PublisherBodyFontProbe publisherBodyFontProbe = nullptr;
  void* publisherBodyFontContext = nullptr;
  char publisherBodyFontName[64] = {};
  bool publisherBodyFontNameResolved = false;
  void resolvePublisherBodyFontName();
  bool publisherBodyFontActive() const;
  // Touch uses the Percent keypad directly. Button devices start on the slider
  // and can open this keypad by holding Confirm, as in the old selector.
  char entryText[8] = {0};
  uint8_t entryLen = 0;
  uint8_t keypadRow = 0;
  uint8_t keypadCol = 0;
  bool keypadBackspaceFocused = false;
  bool percentKeypadActive = false;
  bool percentConfirmLongPressFired = false;
  int percentBeforeKeypad = 0;
  bool hasFootnotes = false;
  bool hasRecentPages = false;
  bool hasDictionary = false;
  bool hasBookmarks = false;
  bool hasClippings = false;
  bool globalStatsEnabled = true;
  bool bookStatsEnabled = true;
  bool isCurrentPageBookmarked = false;
  bool isBookCompleted = false;
  bool showReadingPaceReset = false;
  bool settingsChanged = false;
  bool didChangeSettings = false;
  bool previewDirty = false;
  bool previewFontMetricsChanged = false;
  bool fontPreviewLoading = false;
  int16_t previousDrawerEdge = -1;
  bool draggingSlider = false;
  bool sliderTapPending = false;
  bool buttonFocusActive = false;
  ReaderButtonSliderState buttonSliderState{};
  bool automaticPageTurnActive = false;
  uint16_t autoPageTurnIntervalSeconds = READER_AUTO_PAGE_TURN_MIN_SECONDS;

  ReaderDrawerState state{};
  ReaderSettingsDraft draft{};
  const ReaderSettingsDraft sourceSettings;
  ReaderSettingsDraft lastGoodPreviewSettings{};
  ReaderSettingsChangeMask changeMask = ReaderSettingsChangeMask::None;
  std::array<std::vector<RowId>, READER_DRAWER_TAB_COUNT> rootRows;
  std::vector<RowId> paneRows;
  std::vector<std::string> fontLabels;
  std::vector<uint8_t> fontSettingIndexes;
  std::vector<std::string> enumOptionLabels;
  std::vector<uint8_t> enumOptionValues;
  RowId enumOptionRow = RowId::FontSize;
  StrId enumOptionTitle = StrId::STR_NONE_OPT;
  ReaderDrawerPane enumOptionReturnPane = ReaderDrawerPane::Root;
  int16_t enumOptionSelectedIndex = 0;
  int16_t previewedEnumOptionIndex = -1;
  std::vector<std::string> dictionaryLabels;
  std::vector<std::string> dictionaryPaths;
  std::string bookDictionaryPath;
  std::array<std::string, WINDOW_SIZE> labelWindow{};
  std::array<freeink::ui::ListItem, WINDOW_SIZE> itemWindow{};
  // Owned here rather than as a render-local array, matching itemWindow/labelWindow
  // above: keeps the render task's stack frame small.
  std::array<freeink::ui::KeyGridKey, 12> keypadKeys{};

  SaveSettingsCallback saveReaderSettingsCallback = nullptr;
  void* saveReaderSettingsContext = nullptr;
  SaveBookWordHoldAction saveBookWordHoldAction = nullptr;
  uint8_t bookWordHoldAction = CrossPointSettings::WORD_HOLD_USE_GLOBAL;
  SaveGlobalSettingsCallback saveGlobalSettingsCallback = nullptr;
  void* saveGlobalSettingsContext = nullptr;
  GlobalSettingsEditCallback beginGlobalSettingsEditCallback = nullptr;
  void* beginGlobalSettingsEditContext = nullptr;
  GlobalSettingsEditCallback endGlobalSettingsEditCallback = nullptr;
  void* endGlobalSettingsEditContext = nullptr;
  char dictionaryFontFamilyName[64] = {};
  uint8_t dictionaryFontPointSize = 0;
  bool hasDictionaryFontOverride = false;
  DictionaryFontChangedCallback dictionaryFontChangedCallback = nullptr;
  void* dictionaryFontChangedContext = nullptr;
  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};
  RedrawTouchQueue redrawTouches;  // taps during a redraw (main loop only)
  int visibleRows = 1;
  freeink::ui::Rect drawerHandleRect{};

  static void drawerScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onTabEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onDismissEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onR3Event(const freeink::ui::ActionEvent& event, void* user);
  static void onBackEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onSliderEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onStepEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onConfirmEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onKeypadKeyEvent(const freeink::ui::ActionEvent& event, void* user);
  static void onKeypadBackspaceEvent(const freeink::ui::ActionEvent& event, void* user);

  void buildDrawer(UiApp::ScreenType& screen);

  // The reading menu (beta.4 "Menu de lecture" mockup): with the BookOrbit theme on touch the
  // drawer opens on a bar over the page's top (back, chapter, more) and a panel at its foot:
  // the position, then six actions. Text leads to the font tab and More to every other tab,
  // whose Back returns to the panel.
  enum class R3Action : uint8_t {
    Chapters,
    Text,
    Bookmarks,
    Annotations,
    Dictionary,
    GoTo,
    SwitchBook,
    Quit,
    Sync,
    Light,
    More,
    Close,
    Count
  };
  // Button focus order: back, the six actions, then more.
  // Physical buttons walk the sheet as it reads: the top icons, the grid, then the two
  // full-width actions.
  static constexpr R3Action kR3Order[] = {R3Action::Sync,      R3Action::Light,       R3Action::More,
                                          R3Action::Close,     R3Action::Chapters,    R3Action::Text,
                                          R3Action::Bookmarks, R3Action::Annotations, R3Action::Dictionary,
                                          R3Action::GoTo,      R3Action::SwitchBook,  R3Action::Quit};
  static constexpr int kR3OrderCount = static_cast<int>(sizeof(kR3Order) / sizeof(kR3Order[0]));
  static constexpr bool r3Mode = true;
  bool r3PanelShown = false;
  int8_t r3Focus = -1;           // -1: no button focus yet
  bool r3PaneFromPanel = false;  // a pane opened from the reading panel returns to it
  // "More actions" and its subpages (EpubReaderDrawerMenu.cpp), in portrait: full-page lists.
  // state.menuPage is the page under the pane; a pane that only lists choices takes the whole
  // page too, one with a live preview or a keypad stays a sheet over the book.
  std::vector<RowId> menuRows;
  uint32_t menuGroups = 0;
  std::array<int8_t, READER_MENU_PAGE_COUNT> menuSelected{};  // the row each page was left on
  bool pageBehindPending = false;  // a sheet replaces a full page: the main loop repaints the book first
  std::array<uint8_t, ReaderMenuPageCatalog::MAX_GROUPS> menuGroupLabels{};
  bool menuPagesApply() const;
  bool menuShown() const { return state.menuPage != ReaderMenuPage::None; }
  bool tabsShown() const { return !menuShown() && !r3PaneFromPanel; }
  bool fullPage() const;      // the whole screen: a menu, a list of choices or the Text page
  bool fullPageList() const;  // the same without the Text page
  void openMenuPage(ReaderMenuPage page, bool returning = false);
  bool showMenuFocus();
  void loadMenuRows();
  void closeMenuPane();
  void showPageBehind() { pageBehindPending = true; }
  MenuPage::List menuList() const;
  int listCount() const;
  int listTopIndex() const;
  void setListTopIndex(int top);
  void buildMenuPage(UiApp::ScreenType& screen);
  const char* menuTitle() const;
  const freeink::Icon* menuIcon(RowId row) const;
  void buildR3Panel(UiApp::ScreenType& screen);
  bool r3ActionAvailable(R3Action action) const;
  void activateR3(R3Action action);
  void showR3Panel(bool shown);
  bool handleR3ButtonInput();
  int r3PanelTop() const;
  // The Text page (interface v10): a specimen set with the draft settings, then size, line
  // spacing, margins, darkness and weight with step buttons, the font and the justification,
  // and Text options beside Done. Its taps share ACTION_R3 (the handler table is full):
  // values from kR3TextBase are row * 4 + control.
  enum class R3TextRow : uint8_t { Size, Line, Margins, Darkness, Weight, Font, Justify, Options, Done, Count };
  enum class R3TextControl : uint8_t { Minus = 0, Plus = 1, Tap = 2 };
  static constexpr int16_t kR3TextBase = 32;
  static constexpr int kR3TextRowCount = static_cast<int>(R3TextRow::Count);
  bool r3TextShown = false;
  bool r3TextEditing = false;  // buttons: Confirm on a stepper row switches Previous/Next to -/+
  int8_t r3TextFocus = -1;
  bool r3TextDrawn = false;      // the page is on the panel, specimen included
  bool r3TextFocusOnly = false;  // the next frame only moves the button focus
  void moveR3TextFocus();
  // Everything below the specimen: all that the button focus changes.
  static Rect r3TextControlsRect(const GfxRenderer& renderer);
  void showR3Text();
  void buildR3TextPane(UiApp::ScreenType& screen);
  void stepR3Text(R3TextRow row, int direction);
  void onR3TextControl(R3TextRow row, R3TextControl control);
  bool handleR3TextButtonInput();
  using SpecimenModel = ReaderPreviewModel<256, 32, 2, false>;
  std::unique_ptr<SpecimenModel> specimen;
  static Rect specimenRect(const GfxRenderer& renderer);
  void renderSpecimen(const ReaderSettingsDraft& settings, int fontId);
  bool previewReady() const;
  const char* r3TextValue(R3TextRow row, char* buffer, size_t size) const;
  bool r3TextRowActive(R3TextRow row) const;
  void loadR3TextWeightProfile();
  void drawButtonBookHeader();
  void renderPreviewUnavailable();
  void buildTabBar(UiApp::ScreenType& screen, freeink::ui::Rect rect, bool drawBottomRule);
  void buildPaneHeader(UiApp::ScreenType& screen);
  void buildRows(UiApp::ScreenType& screen);
  void buildSimplePane(UiApp::ScreenType& screen);
  void buildCharacterSpacingPane(UiApp::ScreenType& screen);
  void buildSpacingPane(UiApp::ScreenType& screen);
  void buildMarginsPane(UiApp::ScreenType& screen);
  void buildPercentPane(UiApp::ScreenType& screen);
  void buildPercentSlider(UiApp::ScreenType& screen);
  void buildStablePagePane(UiApp::ScreenType& screen);
  // Shared by both panes: a readout with a backspace icon, and a 4x3 grid (1-9 / 0,
  // ., OK; Percent only enables "."). There is no separate Confirm button; button
  // devices move focus through the grid and press Confirm on OK.
  void buildDrawerKeypad(UiApp::ScreenType& screen, bool allowDecimal, const char* value);
  void buildAutoPageTurnPane(UiApp::ScreenType& screen);
  void buildConfirmButton(UiApp::ScreenType& screen);
  void buildDictionaryPane(UiApp::ScreenType& screen);
  int currentFontSelectionIndex() const;
  void buildFontFamilyPane(UiApp::ScreenType& screen);
  void buildEnumOptionsPane(UiApp::ScreenType& screen);
  void buildTtfRenderingPane(UiApp::ScreenType& screen);

  const std::vector<RowId>& activeRows() const;
  int activeTopIndex() const;
  void activateRow(RowId row);
  void activateListIndex(int index);
  void openPane(ReaderDrawerPane pane);
  void closePane();
  void changeTab(ReaderDrawerTab tab);
  void closeAndReturn(bool cancelled, EpubReaderMenuAction action = EpubReaderMenuAction::GO_HOME,
                      bool reopenDrawer = true);
  void commitSettings();
  static ReaderSettingsDraft captureSettings();
  static void applySettings(const ReaderSettingsDraft& settings);
  void markSettingChanged(ReaderSettingsChangeMask mask);
  void moveSelection(bool forward, bool page);
  void scrollBy(int delta);
  void showEnumOptions(RowId row);
  void openEnumOptions(RowId row, StrId title, std::vector<std::string> labels, std::vector<uint8_t> values,
                       int selectedIndex);
  void selectEnumOption(int index);
  void completePercentSelection();
  void completeStablePageSelection();
  void completeAutoPageTurnSelection();
  void notifyDictionaryFontChanged();
  void toggleSetting(RowId row);
  void adjustActiveSlider(int delta);
  void adjustButtonSlider(int direction);
  void setActiveSliderPermille(int16_t permille);
  void appendKeypadDigit(char digit);
  void appendKeypadDecimalPoint();
  void backspaceKeypadEntry();
  void resetKeypadEntry();
  void enterPercentKeypad();
  void exitPercentKeypad();
  void adjustPercentSlider(int steps);
  void moveKeypadFocus(int rowDelta, int colDelta);
  void activateKeypadFocus();
  // Parses entryText (if any digits were typed) into percent/stablePage so the
  // grid's OK key always reads the latest typed value.
  void syncKeypadValue();
  int16_t drawerHeight() const;
  freeink::ui::Rect previewBounds() const;
  bool renderPreview(int& previewFontId, std::optional<FontCacheManager::PrewarmScope>& prewarmScope);
  void renderPreviewWithAntiAliasing(int previewFontId);
  void renderPreviewContents(const ReaderSettingsDraft& previewSettings, int previewFontId);
  void renderPreviewText(const ReaderSettingsDraft& previewSettings, int previewFontId);
  void discoverFonts();
  void refreshTtfRenderingRow();
  OptionPopup ttfResetPopup;
  TtfRenderProfile ttfRenderProfile{};
  TtfRenderProfile initialTtfRenderProfile{};
  bool ttfRenderingChanged = false;

  void rebuildTtfRenderingRows();
  void showTtfRenderingOptions(RowId row);
  bool saveTtfRenderingProfile();
  void finishTtfRenderingEdit();
  void discoverDictionaries();
  bool saveBookDictionary(const std::string& path);
  const char* rowLabel(RowId row) const;
  const char* rowValue(RowId row, char* buffer, size_t bufferSize) const;
  bool rowIsToggle(RowId row) const;
  bool rowShowsNavigationCaret(RowId row) const;
  bool rowToggleValue(RowId row) const;
  const char* paneTitle() const;
};
