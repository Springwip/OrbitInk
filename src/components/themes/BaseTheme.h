#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "AppCapabilities.h"
#include "components/OptionLabels.h"
#include "fontIds.h"
#include "util/ReaderStatusBarConfig.h"

class Bitmap;
class GfxRenderer;
struct RecentBook;
struct BookReadingStats;
struct GlobalReadingStats;

struct Rect {
  int x;
  int y;
  int width;
  int height;

  explicit Rect(int x = 0, int y = 0, int width = 0, int height = 0) : x(x), y(y), width(width), height(height) {}
};

// Where a bitmap lands centered in target, shrunk to fit and never enlarged.
Rect fittedBitmapRect(const Bitmap& bitmap, const Rect& target);
// The pixels GfxRenderer::drawBitmap(bitmap, x, y, maxWidth, maxHeight) covers: it only
// scales down, keeps the aspect ratio and starts at (x, y). A cover's frame follows this
// rectangle, so no white band shows between the picture and its frame.
Rect drawnBitmapRect(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight);

struct TabInfo {
  const char* label;
  bool selected;
};

struct ReaderStatusBarContent {
  // Readers share one frame's sample between bars; -1 samples locally for previews/global bars.
  int batteryPercentage = -1;
  bool outsideReader = false;
  float bookProgress = 0;
  float chapterProgress = -1;
  int chapterPage = 0;
  int chapterPageCount = 0;
  int stablePage = 0;
  int stablePageCount = 0;
  const char* bookTitle = nullptr;
  const char* chapterTitle = nullptr;
  const char* timeLeftBook = nullptr;
  const char* timeLeftChapter = nullptr;
  const char* previewClock = nullptr;
  const char* autoTurnLabel = nullptr;
  // Chapter starts in thousandths of the book (util/ChapterMarks.h): the book progress
  // bar is cut there. Borrowed for this draw call; null or empty draws a plain bar.
  const std::vector<uint16_t>* chapterMarks = nullptr;
  bool bookmarked = false;
  bool showProgress = true;
  bool pageCountEstimated = false;
  bool darkMode = false;
  int edgePadding = 0;
  int previewOriginY = -1;
  // Optional borrowed bounds, used only during this draw call.
  const Rect* horizontalBounds = nullptr;
};

enum class ThemeTabBarAppearance : uint8_t {
  Pill,
  BorderedText,
};

// The Classic and Lyra-derived themes share the same status-bar artwork.
// Keep its bounds in one place so changing a theme cannot subtly shift the
// clock or battery percentage relative to the other main themes.
namespace StatusBarMetrics {
constexpr int batteryWidth = 15;
constexpr int batteryHeight = 12;
constexpr int sideInset = 12;
}  // namespace StatusBarMetrics

struct ThemeMetrics {
  int batteryWidth;
  int batteryHeight;

  int topPadding;
  int batteryBarHeight;
  int headerHeight;
  int verticalSpacing;

  int previewPadding;
  int previewHeightPercent;

  int contentSidePadding;
  int listRowHeight;
  int listWithSubtitleRowHeight;
  // FreeInkUI screens take shape from the theme and size from UIScale.
  int listRowGap;
  int listRowRadius;
  int listInset;
  int listSidePadding;
  int listSelectionStyle;
  int listScrollWidth;
  int listScrollSide;
  bool listTitleBold;
  int headerSidePadding;
  int headerUnderlineSize;
  int headerTitleAlign;
  int headerBatterySide;
  bool headerBatteryDetached;
  int menuRowHeight;
  int menuSpacing;

  int tabSpacing;
  int tabBarHeight;
  ThemeTabBarAppearance tabBarAppearance;

  int scrollBarWidth;
  int scrollBarRightOffset;

  int homeTopPadding;
  int homeCoverHeight;
  int homeCoverTileHeight;
  int homeRecentBooksCount;
  bool homeContinueReadingInMenu;
  int homeMenuTopOffset;

  int buttonHintsHeight;
  int sideButtonHintsWidth;

  int progressBarHeight;
  int progressBarMarginTop;
  int statusBarHorizontalMargin;
  int statusBarVerticalMargin;
  int keyboardKeyHeight;
  int keyboardKeySpacing;
  bool keyboardCenteredText;
  int keyboardVerticalOffset;
  int keyboardTextFieldWidthPercent;
  int keyboardWidthPercent;

  float popupTopOffsetRatio;
  int popupMarginX;
  int popupMarginY;
  int popupFrameThickness;
  int popupCornerRadius;
  bool popupTextBold;
  bool popupTextInverted;
  int popupTextBaselineOffsetY;
  int popupProgressBarHeight;
  bool popupProgressDrawOutline;
  bool popupProgressClampPercent;
  bool popupProgressFillInverted;
  bool popupProgressOutlineInverted;

  int optionPopupItemSpacing;
  int optionPopupInnerPadding;
  int optionPopupSelectionHPadding;
  int optionPopupSelectionVPadding;
  int optionPopupTitleGap;
  bool optionPopupUseSmallFont;
  bool optionPopupOptionFontBold;
  int optionPopupSelectionRadius;
  bool optionPopupSelectionLight;
  bool optionPopupDrawAllRows;
  int optionPopupDialogSideMargin;
  bool optionPopupTitleSeparator;

  int textFieldHorizontalPadding;
  int textFieldNormalThickness;
  int textFieldCursorThickness;
  int textFieldLineEndOffset;
};

// Scales a theme's pixel metrics for the high-density UI (Metalio E-Ink 4 Plus, 297 ppi). Counts, percentages,
// alignments and the Home cover heights (tied to the cached cover thumbnail sizes) keep their values. On every
// other build ORBITINK_UI_PX is the identity, so the metrics are unchanged.
constexpr ThemeMetrics densityScaledMetrics(ThemeMetrics m) {
#if ORBITINK_UI_DENSITY_HIGH
  for (int* px : {&m.topPadding,
                  &m.batteryBarHeight,
                  &m.headerHeight,
                  &m.verticalSpacing,
                  &m.previewPadding,
                  &m.contentSidePadding,
                  &m.listRowHeight,
                  &m.listWithSubtitleRowHeight,
                  &m.listRowGap,
                  &m.listRowRadius,
                  &m.listInset,
                  &m.listSidePadding,
                  &m.listScrollWidth,
                  &m.headerSidePadding,
                  &m.headerUnderlineSize,
                  &m.menuRowHeight,
                  &m.menuSpacing,
                  &m.tabSpacing,
                  &m.tabBarHeight,
                  &m.scrollBarWidth,
                  &m.scrollBarRightOffset,
                  &m.buttonHintsHeight,
                  &m.sideButtonHintsWidth,
                  &m.progressBarHeight,
                  &m.progressBarMarginTop,
                  &m.statusBarHorizontalMargin,
                  &m.statusBarVerticalMargin,
                  &m.keyboardKeyHeight,
                  &m.keyboardKeySpacing,
                  &m.keyboardVerticalOffset,
                  &m.popupMarginX,
                  &m.popupMarginY,
                  &m.popupFrameThickness,
                  &m.popupCornerRadius,
                  &m.popupTextBaselineOffsetY,
                  &m.popupProgressBarHeight,
                  &m.optionPopupItemSpacing,
                  &m.optionPopupInnerPadding,
                  &m.optionPopupSelectionHPadding,
                  &m.optionPopupSelectionVPadding,
                  &m.optionPopupTitleGap,
                  &m.optionPopupSelectionRadius,
                  &m.optionPopupDialogSideMargin,
                  &m.textFieldHorizontalPadding,
                  &m.textFieldNormalThickness,
                  &m.textFieldCursorThickness,
                  &m.textFieldLineEndOffset}) {
    *px = ORBITINK_UI_PX(*px);
  }
#endif
  return m;
}

enum UIIcon {
  Folder,
  Text,
  Image,
  Book,
  BookmarkIcon,
  File,
  Recent,
  Settings,
  Transfer,
  Library,
  Opds,
  Wifi,
  Hotspot,
  Chart,
  BookCheck,
  Plugins,
  BookOrbit,
  HomeLayout,  // the BookOrbit Home's Customize
};

// Default theme implementation (Classic Theme)
// Additional themes can inherit from this and override methods as needed

namespace BaseMetrics {
constexpr ThemeMetrics values = densityScaledMetrics(ThemeMetrics{.batteryWidth = StatusBarMetrics::batteryWidth,
                                                                  .batteryHeight = StatusBarMetrics::batteryHeight,
                                                                  .topPadding = 5,
                                                                  .batteryBarHeight = 45,
                                                                  .headerHeight = 70,
                                                                  .verticalSpacing = 10,
                                                                  .previewPadding = 12,
                                                                  .previewHeightPercent = 30,
                                                                  .contentSidePadding = 20,
                                                                  .listRowHeight = 30,
                                                                  .listWithSubtitleRowHeight = 50,
                                                                  .listRowGap = 0,
                                                                  .listRowRadius = 0,
                                                                  .listInset = 0,
                                                                  .listSidePadding = 20,
                                                                  .listSelectionStyle = 0,
                                                                  .listScrollWidth = 4,
                                                                  .listScrollSide = 0,
                                                                  .listTitleBold = false,
                                                                  .headerSidePadding = 18,
                                                                  .headerUnderlineSize = 0,
                                                                  .headerTitleAlign = 1,
                                                                  .headerBatterySide = 0,
                                                                  .headerBatteryDetached = true,
                                                                  .menuRowHeight = 45,
                                                                  .menuSpacing = 8,
                                                                  .tabSpacing = 10,
                                                                  .tabBarHeight = 50,
                                                                  .tabBarAppearance = ThemeTabBarAppearance::Pill,
                                                                  .scrollBarWidth = 4,
                                                                  .scrollBarRightOffset = 5,
                                                                  .homeTopPadding = 40,
                                                                  .homeCoverHeight = 370,
                                                                  .homeCoverTileHeight = 370,
                                                                  .homeRecentBooksCount = 1,
                                                                  .homeContinueReadingInMenu = false,
                                                                  .homeMenuTopOffset = 10,
                                                                  .buttonHintsHeight = 40,
                                                                  .sideButtonHintsWidth = 30,
                                                                  .progressBarHeight = 16,
                                                                  .progressBarMarginTop = 1,
                                                                  .statusBarHorizontalMargin = 5,
                                                                  .statusBarVerticalMargin = 19,
                                                                  .keyboardKeyHeight = 56,
                                                                  .keyboardKeySpacing = 0,
                                                                  .keyboardCenteredText = false,
                                                                  .keyboardVerticalOffset = -13,
                                                                  .keyboardTextFieldWidthPercent = 85,
                                                                  .keyboardWidthPercent = 94,
                                                                  .popupTopOffsetRatio = 0.075f,
                                                                  .popupMarginX = 15,
                                                                  .popupMarginY = 15,
                                                                  .popupFrameThickness = 2,
                                                                  .popupCornerRadius = 0,
                                                                  .popupTextBold = true,
                                                                  .popupTextInverted = true,
                                                                  .popupTextBaselineOffsetY = -2,
                                                                  .popupProgressBarHeight = 4,
                                                                  .popupProgressDrawOutline = false,
                                                                  .popupProgressClampPercent = false,
                                                                  .popupProgressFillInverted = true,
                                                                  .popupProgressOutlineInverted = true,
                                                                  .optionPopupItemSpacing = 6,
                                                                  .optionPopupInnerPadding = 16,
                                                                  .optionPopupSelectionHPadding = 8,
                                                                  .optionPopupSelectionVPadding = 4,
                                                                  .optionPopupTitleGap = 10,
                                                                  .optionPopupUseSmallFont = true,
                                                                  .optionPopupOptionFontBold = true,
                                                                  .optionPopupSelectionRadius = 0,
                                                                  .optionPopupSelectionLight = false,
                                                                  .optionPopupDrawAllRows = false,
                                                                  .optionPopupDialogSideMargin = 20,
                                                                  .optionPopupTitleSeparator = true,
                                                                  .textFieldHorizontalPadding = 6,
                                                                  .textFieldNormalThickness = 1,
                                                                  .textFieldCursorThickness = 3,
                                                                  .textFieldLineEndOffset = 0});
}

class BaseTheme {
 public:
  virtual ~BaseTheme() = default;
  // OrbitInk draws every screen with MinimalTheme (beta.3 n° 4). The pure methods below are
  // the ones MinimalTheme or LyraTheme draw; BaseTheme keeps only what they share.

  // Component drawing methods
  void drawProgressBar(const GfxRenderer& renderer, Rect rect, size_t current, size_t total) const;
  void drawBatteryLeft(const GfxRenderer& renderer, Rect rect, uint16_t percentage, bool showPercentage = true,
                       bool foregroundBlack = true,
                       int fontId = SMALL_FONT_ID) const;  // Left aligned (reader mode)
  void drawBatteryRight(const GfxRenderer& renderer, Rect rect, uint16_t percentage, bool showPercentage = true,
                        bool foregroundBlack = true,
                        int fontId = SMALL_FONT_ID) const;  // Right aligned (UI headers)
  virtual void fillBatteryIcon(const GfxRenderer& renderer, Rect rect, uint16_t percentage,
                               bool foregroundBlack = true) const;
  // Battery levels above 100 mean "unknown" (a silent fuel gauge): drawn as "-" and an empty
  // outline. readerBatteryPercentage() is the live level, or unknown.
  // (battery_level::UNKNOWN, src/util/BatteryLevel.h)
  static void formatBatteryPercent(char* out, size_t size, uint16_t percentage);
  static uint16_t readerBatteryPercentage();
  // Button hint labels use three states: non-empty labels draw an active hint,
  // an empty string clears an inactive slot, and nullptr preserves the existing
  // background without drawing or registering a target.
  virtual void drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                               const char* btn4, bool allowInvertedText = false) const = 0;
  virtual void drawSideButtonHints(const GfxRenderer& renderer, const char* topBtn, const char* bottomBtn) const = 0;
  virtual int getMenuRowHeight(const GfxRenderer& renderer) const;
  virtual int getListRowStep(bool hasSubtitle, int rowHeightScale = 1) const = 0;
  virtual int getListPageItems(int contentHeight, bool hasSubtitle, int rowHeightScale = 1) const = 0;
  // totalItemCount sizes the scroll indicator when the list is a loaded prefix of
  // a longer server-side listing (itemCount rows exist, totalItemCount are known
  // to exist). Rows are still drawn from the first itemCount entries only; -1
  // keeps the indicator based on itemCount.
  virtual void drawList(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                        const std::function<std::string(int index)>& rowTitle,
                        const std::function<std::string(int index)>& rowSubtitle = nullptr,
                        const std::function<UIIcon(int index)>& rowIcon = nullptr,
                        const std::function<std::string(int index)>& rowValue = nullptr, bool highlightValue = false,
                        const std::function<bool(int index)>& rowDimmed = nullptr,
                        const std::function<bool(int index)>& isHeader = nullptr, int rowHeightScale = 1,
                        bool showSelection = true, int totalItemCount = -1) const = 0;
  virtual void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                          bool readerContext = false, bool showStatus = true, bool filenameTitle = false) const = 0;
  virtual void drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label,
                             const char* rightLabel = nullptr) const = 0;
  virtual void drawTabBar(const GfxRenderer& renderer, Rect rect, const std::vector<TabInfo>& tabs,
                          bool selected) const = 0;
  virtual bool tabIndexFromPoint(const GfxRenderer& renderer, Rect rect, const std::vector<TabInfo>& tabs, int x, int y,
                                 int& index) const = 0;
  virtual void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                   int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                   bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
                                   const BookReadingStats* stats = nullptr, float progressPercent = -1.0f,
                                   const GlobalReadingStats* globalStats = nullptr,
                                   const char* currentChapterTitle = nullptr) const = 0;
  virtual void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                              const std::function<const char*(int index)>& buttonLabel,
                              const std::function<UIIcon(int index)>& rowIcon) const = 0;
  // With preserveBackdrop, leave the popup on the display but restore the backing
  // pixels for the next redraw. An empty rect means preservation failed and the
  // popup was skipped. Caller must own RenderLock.
  virtual Rect drawPopup(const GfxRenderer& renderer, const char* message, bool preserveBackdrop = false) const;
  virtual void drawOptionPopup(const GfxRenderer& renderer, const char* title, OptionLabels options, int selectedIndex,
                               bool showConfirmationFooter = false, const char* cancelLabel = nullptr,
                               const char* saveLabel = nullptr, bool saveFocused = false, int primaryOptionIndex = -1,
                               const char* noteLabel = nullptr, const char* noteBody = nullptr,
                               int firstOptionIndex = -1, const char* secondNoteLabel = nullptr,
                               const char* secondNoteBody = nullptr) const;
  virtual void fillPopupProgress(const GfxRenderer& renderer, const Rect& layout, const int progress) const;
  // title is borrowed and must stay alive for the call; pass nullptr or "" for none.
  virtual void drawReaderStatusBar(const GfxRenderer& renderer, ReaderStatusBarPosition position,
                                   const ReaderStatusBarContent& content,
                                   const ReaderStatusBarConfig* overrideConfig = nullptr) const;
  void drawDisplayStatusBar(const GfxRenderer& renderer, int topY, const Rect* horizontalBounds = nullptr) const;
#ifdef SIMULATOR
  // Smoke-test hook: origin Y of the latest drawDisplayStatusBar call (-1 if none since the last take).
  static int takeLastDisplayStatusBarOriginY();
  // The OrbitInk status band reports its own text top through this.
  static void noteDisplayStatusBarOriginY(int y);
#endif
  virtual void drawHelpText(const GfxRenderer& renderer, Rect rect, const char* label) const;
  virtual void drawTextField(const GfxRenderer& renderer, Rect rect, const int textWidth, bool cursorMode = false,
                             int contentStartX = 0, int contentWidth = 0) const;
  virtual bool showsFileIcons() const = 0;
  virtual bool usesCompactFileBrowserRows() const = 0;
  virtual int compactFileBrowserRowHeight(const GfxRenderer&) const = 0;

  // Shared constants and helpers for battery drawing (used by all themes)
  static constexpr int batteryPercentSpacing = 4;
  static void drawBatteryOutline(const GfxRenderer& renderer, int x, int y, int battWidth, int rectHeight,
                                 bool foregroundBlack = true);
  static void drawBatteryLightningBolt(const GfxRenderer& renderer, int boltX, int boltY, bool foregroundBlack = false);
};
