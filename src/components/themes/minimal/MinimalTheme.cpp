#include "MinimalTheme.h"

#include <Arduino.h>
#include <Bitmap.h>
#include <Epub.h>
#include <FreeInkUIGfxRenderer.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "CalibratedThemeLayout.h"
#include "InputFocus.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/OrbitNavBar.h"
#include "components/TouchRegistry.h"
#include "components/UIScale.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeLayout.h"
#include "fontIds.h"

namespace {
struct MinimalQuote {
  const char* text;
  const char* author;
};

bool tabSlotIndexFromPoint(const Rect rect, const int tabCount, const int x, const int y, int& index) {
  if (tabCount <= 0 || rect.width <= 0 || y < rect.y || y >= rect.y + rect.height || x < rect.x ||
      x >= rect.x + rect.width) {
    return false;
  }

  index = std::min(tabCount - 1, ((x - rect.x) * tabCount) / rect.width);
  return true;
}

constexpr MinimalQuote kQuotes[] = {
    {"\"Nobody can guess how a person’s life or a people’s fate may be changed by one book, or one poem, or even a "
     "single sentence.\"",
     "Ursula K. Le Guin"},
    {"\"I have always imagined that Paradise will be a kind of library.\"", "Jorge Luis Borges"},
    {"\"A reader lives a thousand lives before he dies. The man who never reads lives only one.\"",
     "George R.R. Martin"},
    {"\"So many books, so little time.\"", "Frank Zappa"},
    {"\"If you only read the books that everyone else is reading, you can only think what everyone else is thinking.\"",
     "Haruki Murakami"},
    {"\"Books are mirrors: you only see in them what you already have inside you.\"", "Carlos Ruiz Zafón"},
    {"\"Books are a uniquely portable magic.\"", "Stephen King"}};

constexpr int kCoverCornerRadius = 8;
constexpr int kProgressBarHeight = 6;
constexpr int kButtonCornerRadius = 6;
constexpr int kFileBrowserIconSize = 24;
constexpr int kFileBrowserRowVerticalPadding = 6;
constexpr int kFileBrowserTextGap = 8;
constexpr int kFileBrowserValueMaxWidth = 76;
constexpr int kCoverTopOffset = 0;
constexpr int kProgressBlockGap = 8;
constexpr int kProgressBarGap = 4;
constexpr int kProgressLabelGap = 5;
int homeButtonHintSelection = -1;

// The Home menu: tiles drawn like the BookOrbit Home's, in as many columns as the width
// holds, from where the BookOrbit Home's tiles start down to the button hints. Anchored at
// the top like Home's pages, a tile keeps its place whatever the number of entries.
using BookOrbitHomeLayout::kGap;
using BookOrbitHomeLayout::kMargin;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kRingWidth;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeLayout::kTitleRowTop;
constexpr int kMenuMinTileWidth = 200;  // two columns in portrait, three in landscape
constexpr int kMenuIconSize = 32;
constexpr int kMenuIconGap = 8;
constexpr int kMenuLabelLines = 2;
constexpr int kMenuDotRadius = 4;
constexpr int kMenuDotPitch = 15;

struct MenuGrid {
  Rect block;  // a full page of tiles
  int columns = 1;
  int pageRows = 1;
  int tileHeight = 0;

  int pageItems() const { return columns * pageRows; }
};

MenuGrid menuGrid(const GfxRenderer& renderer, const int buttonCount) {
  MenuGrid grid;
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !gpio.hasTouch(), false);
  // Under R3's heading on OrbitInk screens (title baseline 91, content from about 132).
  const int top = OrbitInkUi::chromeApplies() ? OrbitInkTokens::r3(132) : BookOrbitHomeLayout::grid(renderer).top;
  const int height = std::max(0, safe.y + safe.height - kGap - top);
  const int width = safe.width - 2 * kMargin;

  grid.columns = std::clamp((width + kGap) / (kMenuMinTileWidth + kGap), 1, std::max(1, buttonCount));
  grid.tileHeight =
      2 * kPad + kMenuIconSize + kMenuIconGap + kMenuLabelLines * renderer.getLineHeight(uiScaleSpec().bodyFontId);
  const int rows = (buttonCount + grid.columns - 1) / grid.columns;
  grid.pageRows = std::clamp((height + kGap) / (grid.tileHeight + kGap), 1, std::max(1, rows));

  const int blockHeight = grid.pageRows * grid.tileHeight + (grid.pageRows - 1) * kGap;
  grid.block = Rect{safe.x + kMargin, top, width, blockHeight};
  return grid;
}

// A row with fewer tiles than columns, the last one, spreads them over the whole width.
Rect menuTileRect(const MenuGrid& grid, const int buttonCount, const int index) {
  const int slot = index % grid.pageItems();
  const int column = slot % grid.columns;
  const int inRow = std::min(grid.columns, buttonCount - (index - column));
  const int width = (grid.block.width - (inRow - 1) * kGap) / inRow;
  const int x = grid.block.x + column * (width + kGap);
  const int right = column == inRow - 1 ? grid.block.x + grid.block.width : x + width;
  return Rect{x, grid.block.y + slot / grid.columns * (grid.tileHeight + kGap), right - x, grid.tileHeight};
}

freeink::ui::Rect uiRect(const int x, const int y, const int width, const int height) {
  return freeink::ui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(width),
                           static_cast<int16_t>(height)};
}

// The icon over its label, wrapped on two lines; a tile three times wider than tall, the
// last row's, puts them side by side on one line instead.
void drawMenuTileContent(const GfxRenderer& renderer, freeink::ui::DrawTarget& target, const Rect& tile,
                         const char* label, const freeink::Icon* icon, freeink::ui::TextStyle style) {
  const int iconSpace = icon != nullptr ? kMenuIconSize + kMenuIconGap : 0;
  if (tile.width >= 3 * tile.height) {
    style.maxLines = 1;
    const int available = tile.width - 2 * kPad - iconSpace;
    const int labelWidth = std::min<int>(available, target.measureText(style.font, label, style).width);
    const int x = tile.x + (tile.width - iconSpace - labelWidth) / 2;
    if (icon != nullptr) drawLucideIcon(renderer, *icon, x, tile.y + (tile.height - kMenuIconSize) / 2);
    target.text(uiRect(x + iconSpace, tile.y, labelWidth, tile.height), label, style);
    return;
  }

  const int labelWidth = tile.width - 2 * kPad;
  const int labelHeight = freeink::ui::measureWrappedText(target, label, style, labelWidth).height;
  const int y = tile.y + (tile.height - iconSpace - labelHeight) / 2;
  if (icon != nullptr) drawLucideIcon(renderer, *icon, tile.x + (tile.width - kMenuIconSize) / 2, y);
  target.text(uiRect(tile.x + kPad, y + iconSpace, labelWidth, labelHeight), label, style);
}

Rect coverImageRectForFrame(const Rect& coverRect);

int progressBlockHeight(const GfxRenderer& renderer) {
  return kProgressBlockGap + renderer.getLineHeight(UI_10_FONT_ID) * 2 + kProgressBarGap + kProgressBarHeight +
         kProgressLabelGap;
}

Rect coverRectForScreen(const GfxRenderer& renderer, Rect content) {
  // Keep room for both progress labels even before reading stats have loaded.
  const int progressHeight = progressBlockHeight(renderer);
  content.height = std::max(0, content.height - progressHeight);
  return CalibratedThemeLayout::fitCover(content, MinimalMetrics::homeCoverWidth,
                                         MinimalMetrics::values.homeCoverHeight, true);
}

Rect coverImageRectForFrame(const Rect& coverRect) {
  const int imageW = std::min(coverRect.width, MinimalMetrics::homeCoverImageWidth);
  const int imageH = std::min(coverRect.height, MinimalMetrics::homeCoverImageHeight);
  return Rect{coverRect.x + (coverRect.width - imageW) / 2, coverRect.y + (coverRect.height - imageH) / 2, imageW,
              imageH};
}

std::string coverPathForImageRect(const RecentBook& book, const Rect& imageRect) {
  if (book.coverBmpPath.empty()) {
    return {};
  }

  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, ORBITINK_DATA_DIR).getAdaptiveThumbBmpPath(imageRect.width, imageRect.height);
  }

  return UITheme::getCoverThumbPath(book.coverBmpPath, imageRect.width, imageRect.height, false);
}

uint8_t selectedQuoteIndex() {
  static bool initialized = false;
  static uint8_t index = 0;
  if (!initialized) {
    index = static_cast<uint8_t>((millis() / 137u) % (sizeof(kQuotes) / sizeof(kQuotes[0])));
    initialized = true;
  }
  return index;
}

int centeredRowY(const int rowY, const int rowHeight, const int contentHeight) {
  return rowY + std::max(0, rowHeight - contentHeight) / 2;
}

void drawProgressBlock(const GfxRenderer& renderer, const Rect& coverRect, const BookReadingStats* stats,
                       float progressPercent, const bool inverted) {
  if ((stats == nullptr || stats->totalReadingSeconds == 0) && progressPercent < 0.0f) {
    return;
  }

  const int barW = coverRect.width;
  const int barX = coverRect.x;
  const int durationY = coverRect.y + coverRect.height + kProgressBlockGap;
  const int barY = durationY + renderer.getLineHeight(UI_10_FONT_ID) + kProgressBarGap;
  const bool textBlack = !inverted;

  if (stats != nullptr && stats->totalReadingSeconds > 0) {
    char duration[32];
    BookReadingStats::formatDuration(stats->totalReadingSeconds, duration, sizeof(duration));
    const auto visible = renderer.truncatedText(UI_10_FONT_ID, duration, barW);
    renderer.drawText(UI_10_FONT_ID, barX, durationY, visible.c_str(), textBlack);
  }

  if (progressPercent < 0.0f) {
    return;
  }

  const int progress = std::clamp(static_cast<int>(progressPercent + 0.5f), 0, 100);
  const int fillW = (barW * progress) / 100;
  if (inverted) {
    renderer.drawRect(barX, barY, barW, kProgressBarHeight, false);
    if (fillW > 0) {
      renderer.fillRect(barX, barY, fillW, kProgressBarHeight, false);
    }
  } else {
    renderer.fillRectDither(barX, barY, barW, kProgressBarHeight, Color::LightGray);
    if (fillW > 0) {
      renderer.fillRectDither(barX, barY, fillW, kProgressBarHeight, Color::DarkGray);
    }
  }

  char progressLabel[12];
  snprintf(progressLabel, sizeof(progressLabel), "%d%%", progress);
  const int labelW = renderer.getTextWidth(UI_10_FONT_ID, progressLabel);
  renderer.drawText(UI_10_FONT_ID, barX + barW - labelW, barY + kProgressBarHeight + kProgressLabelGap, progressLabel,
                    textBlack);
}

void drawMissingBookCover(const GfxRenderer& renderer, const Rect& coverRect, const RecentBook& book) {
  constexpr int commonBookCoverHeightRatio = 3;
  constexpr int commonBookCoverWidthRatio = 2;
  const int placeholderHeight =
      std::min(coverRect.height, (coverRect.width * commonBookCoverHeightRatio) / commonBookCoverWidthRatio);
  const Rect placeholderRect{coverRect.x, coverRect.y + (coverRect.height - placeholderHeight) / 2, coverRect.width,
                             placeholderHeight};

  renderer.fillRoundedRect(placeholderRect.x, placeholderRect.y, placeholderRect.width, placeholderRect.height,
                           kCoverCornerRadius, Color::White);
  renderer.drawRoundedRect(placeholderRect.x, placeholderRect.y, placeholderRect.width, placeholderRect.height, 1,
                           kCoverCornerRadius, true);

  const int dividerY = placeholderRect.y + placeholderRect.height / 3;
  renderer.drawLine(placeholderRect.x, dividerY, placeholderRect.x + placeholderRect.width - 1, dividerY, true);

  constexpr int iconSize = 32;
  drawLucideIcon(renderer, icon_book_open_32, placeholderRect.x + (placeholderRect.width - iconSize) / 2,
                 placeholderRect.y + (placeholderRect.height / 3 - iconSize) / 2);

  constexpr int textPadding = 16;
  constexpr int textVerticalPadding = 22;
  constexpr int titleAuthorGap = 28;
  const int textW = placeholderRect.width - textPadding * 2;
  const std::string& titleText = book.title.empty() ? book.path : book.title;
  const int titleLineHeight = renderer.getLineHeight(renderer.filenameFontId(UI_12_FONT_ID));
  const int authorLineHeight = renderer.getLineHeight(renderer.filenameFontId(UI_10_FONT_ID));
  const bool hasAuthor = !book.author.empty();
  auto authorLines = hasAuthor
                         ? renderer.wrappedText(renderer.filenameFontId(UI_10_FONT_ID), book.author.c_str(), textW, 2)
                         : std::vector<std::string>{};
  const int lowerAreaHeight = placeholderRect.y + placeholderRect.height - dividerY;
  const int authorBlockHeight = authorLineHeight * static_cast<int>(authorLines.size());
  const int authorGap = authorLines.empty() ? 0 : titleAuthorGap;
  const int availableTitleHeight = lowerAreaHeight - textVerticalPadding * 2 - authorBlockHeight - authorGap;
  const int maxTitleLines = std::clamp(availableTitleHeight / titleLineHeight, 1, 4);
  auto titleLines =
      renderer.wrappedText(renderer.filenameFontId(UI_12_FONT_ID), titleText.c_str(), textW, maxTitleLines);

  const int titleBlockHeight = titleLineHeight * static_cast<int>(titleLines.size());
  const int totalTextHeight = titleBlockHeight + authorBlockHeight + authorGap;
  int textY = dividerY + std::max(textVerticalPadding, (lowerAreaHeight - totalTextHeight) / 2);

  for (const auto& line : titleLines) {
    if (textY + titleLineHeight > placeholderRect.y + placeholderRect.height) break;
    const int lineW = renderer.getTextWidth(renderer.filenameFontId(UI_12_FONT_ID), line.c_str());
    renderer.drawText(renderer.filenameFontId(UI_12_FONT_ID), placeholderRect.x + (placeholderRect.width - lineW) / 2,
                      textY, line.c_str());
    textY += titleLineHeight;
  }

  if (!authorLines.empty()) {
    textY += titleAuthorGap;
    for (const auto& line : authorLines) {
      if (textY + authorLineHeight > placeholderRect.y + placeholderRect.height) break;
      const int lineW = renderer.getTextWidth(renderer.filenameFontId(UI_10_FONT_ID), line.c_str());
      renderer.drawText(renderer.filenameFontId(UI_10_FONT_ID), placeholderRect.x + (placeholderRect.width - lineW) / 2,
                        textY, line.c_str());
      textY += authorLineHeight;
    }
  }
}

void drawBookCover(const GfxRenderer& renderer, const Rect& coverRect, const RecentBook& book,
                   const Color backgroundColor) {
  bool hasCover = false;
  if (!book.coverBmpPath.empty()) {
    const Rect imageRect = coverImageRectForFrame(coverRect);
    const std::string coverBmpPath = coverPathForImageRect(book, imageRect);
    if (!coverBmpPath.empty() && Storage.exists(coverBmpPath.c_str())) {
      FsFile file;
      if (Storage.openFileForRead("HOME", coverBmpPath, file)) {
        Bitmap bitmap(file);
        if (bitmap.parseHeaders() == BmpReaderError::Ok) {
          const Rect bitmapRect = fittedBitmapRect(bitmap, imageRect);
          renderer.fillRoundedRect(coverRect.x, coverRect.y, coverRect.width, coverRect.height, kCoverCornerRadius,
                                   backgroundColor);
          renderer.fillRoundedRect(bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height, kCoverCornerRadius,
                                   Color::White);
          renderer.drawBitmap(bitmap, bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height);
          renderer.maskRoundedRectOutsideCorners(bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height,
                                                 kCoverCornerRadius, backgroundColor);
          renderer.drawRoundedRect(bitmapRect.x, bitmapRect.y, bitmapRect.width, bitmapRect.height, 1,
                                   kCoverCornerRadius, true);
          hasCover = true;
        }
        file.close();
      }
    }
  }

  if (!hasCover) {
    drawMissingBookCover(renderer, coverRect, book);
  }
}
}  // namespace

void MinimalTheme::drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle,
                              const bool readerContext, const bool showStatus, const bool filenameTitle) const {
  (void)subtitle;
  (void)readerContext;

  renderer.fillRect(0, rect.y, renderer.getScreenWidth(), rect.height, false);

  if (OrbitInkUi::chromeApplies()) {
    // OrbitInk chrome: the shared status band, then the title on the heading line under it
    // (the compact headers draw their own back action and title over an empty one).
    if (title && title[0]) {
      namespace oi = OrbitInkTokens;
      const int width = renderer.getScreenWidth() - 2 * oi::kMargin;
      const int font = OrbitInkUi::headingFont(renderer, title, width);
      const int baseline = std::min(oi::kTitleBaseline, rect.y + rect.height - oi::r3(8));
      const Rect box{oi::kMargin, oi::kStatusBand, width, std::max(0, rect.y + rect.height - oi::kStatusBand)};
      OrbitInkUi::drawText(renderer, filenameTitle ? renderer.filenameFontId(UI_12_FONT_ID) : font, box, baseline,
                           title, OrbitInkUi::Align::Start,
                           font == DISPLAY_FONT_ID && !filenameTitle ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD);
    }
    if (showStatus) drawDisplayStatusBar(renderer, rect.y);
    return;
  }

  if (title) {
    const int titleFontId = filenameTitle ? renderer.filenameFontId(UI_12_FONT_ID) : UI_12_FONT_ID;
    constexpr int titleInsetX = 12;
    const int titleRight = rect.x + rect.width - 12;
    const int maxTitleWidth = titleRight - rect.x - titleInsetX - MinimalMetrics::values.contentSidePadding;
    auto truncatedTitle = renderer.truncatedText(titleFontId, title, maxTitleWidth, EpdFontFamily::BOLD);
    renderer.drawText(titleFontId, rect.x + titleInsetX,
                      rect.y + UITheme::getInstance().getMetrics().batteryBarHeight + 3, truncatedTitle.c_str(), true,
                      EpdFontFamily::BOLD);
    renderer.drawLine(0, rect.y + rect.height - 3, renderer.getScreenWidth() - 1, rect.y + rect.height - 3, 3, true);
  }

  if (showStatus) {
    drawDisplayStatusBar(renderer, rect.y);
  }
}

void MinimalTheme::drawTabBar(const GfxRenderer& renderer, Rect rect, const std::vector<TabInfo>& tabs,
                              const bool selected) const {
  (void)selected;

  if (tabs.empty()) {
    return;
  }

  const int tabCount = static_cast<int>(tabs.size());
  if (OrbitInkUi::chromeApplies()) {
    // Segments (components.md): contiguous equal cells in one 1 px frame, the selected one
    // solid black with a white bold label; internal boundaries drawn once.
    namespace oi = OrbitInkTokens;
    renderer.drawRect(rect.x, rect.y, rect.width, rect.height, oi::kFrame, true);
    for (int i = 0; i < tabCount; i++) {
      const int slotX = rect.x + (i * rect.width) / tabCount;
      const int nextSlotX = rect.x + ((i + 1) * rect.width) / tabCount;
      const Rect slot{slotX, rect.y, nextSlotX - slotX, rect.height};
      const auto& tab = tabs[i];
      TouchRegistry::getInstance().add(slot, i, TouchRegistry::Tab);
      if (tab.selected) renderer.fillRect(slot.x, slot.y, slot.width, slot.height, true);
      if (i > 0 && !tab.selected && !tabs[i - 1].selected) renderer.fillRect(slot.x, slot.y, oi::kFrame, slot.height);
      OrbitInkUi::drawTextInBox(renderer, UI_10_FONT_ID,
                                Rect{slot.x + oi::r3(8), slot.y, slot.width - 2 * oi::r3(8), slot.height}, tab.label,
                                OrbitInkUi::Align::Center, EpdFontFamily::BOLD, !tab.selected);
    }
    return;
  }
  const int lineY = rect.y + rect.height - 1;
  renderer.drawLine(rect.x, rect.y, rect.x + rect.width - 1, rect.y, true);
  renderer.drawLine(rect.x, lineY, rect.x + rect.width - 1, lineY, true);

  for (int i = 0; i < tabCount; i++) {
    const int slotX = rect.x + (i * rect.width) / tabCount;
    const int nextSlotX = rect.x + ((i + 1) * rect.width) / tabCount;
    const int slotWidth = nextSlotX - slotX;
    const auto& tab = tabs[i];
    TouchRegistry::getInstance().add(Rect{slotX, rect.y, slotWidth, rect.height}, i, TouchRegistry::Tab);
    const auto fontStyle = tab.selected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const int textWidth = renderer.getTextWidth(UI_10_FONT_ID, tab.label, fontStyle);
    const int textX = slotX + (slotWidth - textWidth) / 2;
    const int textY = rect.y + (rect.height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
    renderer.drawText(UI_10_FONT_ID, textX, textY, tab.label, true, fontStyle);
  }
}

bool MinimalTheme::tabIndexFromPoint(const GfxRenderer& renderer, const Rect rect, const std::vector<TabInfo>& tabs,
                                     const int x, const int y, int& index) const {
  (void)renderer;
  return tabSlotIndexFromPoint(rect, static_cast<int>(tabs.size()), x, y, index);
}

int MinimalTheme::compactFileBrowserRowHeightFor(const GfxRenderer& renderer) {
  const int textHeight = renderer.getLineHeight(UI_10_FONT_ID) * 2 + kFileBrowserRowVerticalPadding;
  return std::max(kFileBrowserIconSize + kFileBrowserRowVerticalPadding, textHeight);
}

int MinimalTheme::compactFileBrowserRowHeight(const GfxRenderer& renderer) const {
  return compactFileBrowserRowHeightFor(renderer);
}

void MinimalTheme::drawList(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                            const std::function<std::string(int index)>& rowTitle,
                            const std::function<std::string(int index)>& rowSubtitle,
                            const std::function<UIIcon(int index)>& rowIcon,
                            const std::function<std::string(int index)>& rowValue, bool highlightValue,
                            const std::function<bool(int index)>& rowDimmed,
                            const std::function<bool(int index)>& isHeader, const int rowHeightScale,
                            const bool showSelection, const int totalItemCount) const {
  const bool compactFileRows = rowSubtitle != nullptr && rowIcon != nullptr && rowValue != nullptr;
  if (!compactFileRows) {
    LyraTheme::drawList(renderer, rect, itemCount, selectedIndex, rowTitle, rowSubtitle, rowIcon, rowValue,
                        highlightValue, rowDimmed, isHeader, rowHeightScale, showSelection, totalItemCount);
    return;
  }

  drawCompactFileBrowserList(renderer, rect, itemCount, selectedIndex, rowTitle, rowSubtitle, rowIcon, rowValue,
                             rowDimmed, showSelection);
}

void MinimalTheme::drawCompactFileBrowserList(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                                              const std::function<std::string(int index)>& rowTitle,
                                              const std::function<std::string(int index)>& rowSubtitle,
                                              const std::function<UIIcon(int index)>& rowIcon,
                                              const std::function<std::string(int index)>& rowValue,
                                              const std::function<bool(int index)>& rowDimmed, const bool showSelection,
                                              const bool uniformRowHeight, const bool allowTwoLineTitles) {
  if (itemCount <= 0) return;

  const int fileRowHeight = compactFileBrowserRowHeightFor(renderer);
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int folderRowHeight = MinimalMetrics::values.listRowHeight;
  const auto isFolderRow = [&](int index) { return rowSubtitle(index) == "folder"; };
  const auto rowHeightFor = [&](int index) {
    return !uniformRowHeight && isFolderRow(index) ? folderRowHeight : fileRowHeight;
  };
  const auto pageEndFor = [&](int startIndex) {
    int usedHeight = 0;
    int endIndex = startIndex;
    while (endIndex < itemCount) {
      const int nextRowHeight = rowHeightFor(endIndex);
      if (endIndex > startIndex && usedHeight + nextRowHeight > rect.height) break;
      usedHeight += nextRowHeight;
      endIndex++;
    }
    return std::max(startIndex + 1, endIndex);
  };

  int pageStartIndex = 0;
  int pageEndIndex = pageEndFor(pageStartIndex);
  while (selectedIndex >= pageEndIndex && pageEndIndex < itemCount) {
    pageStartIndex = pageEndIndex;
    pageEndIndex = pageEndFor(pageStartIndex);
  }

  int totalPages = 0;
  int currentPage = 0;
  for (int pageStart = 0; pageStart < itemCount;) {
    if (pageStart == pageStartIndex) currentPage = totalPages;
    totalPages++;
    const int nextPageStart = pageEndFor(pageStart);
    if (nextPageStart <= pageStart) break;
    pageStart = nextPageStart;
  }

  const int contentWidth =
      rect.width -
      (totalPages > 1 ? (MinimalMetrics::values.scrollBarWidth + MinimalMetrics::values.scrollBarRightOffset) : 1);

  if (totalPages > 1) {
    const int scrollAreaHeight = rect.height;
    const int scrollBarHeight = std::max(MinimalMetrics::values.scrollBarWidth, scrollAreaHeight / totalPages);
    const int scrollBarY = rect.y + ((scrollAreaHeight - scrollBarHeight) * currentPage) / (totalPages - 1);
    const int scrollBarX = rect.x + rect.width - MinimalMetrics::values.scrollBarRightOffset;
    renderer.drawLine(scrollBarX, rect.y, scrollBarX, rect.y + scrollAreaHeight, true);
    renderer.fillRect(scrollBarX - MinimalMetrics::values.scrollBarWidth, scrollBarY,
                      MinimalMetrics::values.scrollBarWidth, scrollBarHeight, true);
  }

  if (showSelection && selectedIndex >= 0) {
    int selectedY = rect.y;
    for (int i = pageStartIndex; i < selectedIndex; i++) {
      selectedY += rowHeightFor(i);
    }
    const int selectedRowHeight = rowHeightFor(selectedIndex);
    renderer.fillRoundedRect(rect.x + MinimalMetrics::values.contentSidePadding, selectedY,
                             contentWidth - MinimalMetrics::values.contentSidePadding * 2, selectedRowHeight, 6,
                             Color::LightGray);
  }

  const int iconX = rect.x + MinimalMetrics::values.contentSidePadding + kFileBrowserTextGap;
  const int textX = iconX + kFileBrowserIconSize + kFileBrowserTextGap;

  int itemY = rect.y;
  for (int i = pageStartIndex; i < itemCount && i < pageEndIndex; i++) {
    const int rowHeight = rowHeightFor(i);
    const bool folderRow = isFolderRow(i);
    const bool selectedRow = showSelection && i == selectedIndex;
    TouchRegistry::getInstance().add(Rect{rect.x, itemY, contentWidth, rowHeight}, i, TouchRegistry::Item);

    std::string valueText = rowValue(i);
    if (!valueText.empty()) {
      valueText = renderer.truncatedText(UI_10_FONT_ID, valueText.c_str(), kFileBrowserValueMaxWidth);
    }
    const int valueWidth = valueText.empty() ? 0 : renderer.getTextWidth(UI_10_FONT_ID, valueText.c_str());
    const int valueGap = valueText.empty() ? 0 : kFileBrowserTextGap;
    const int textWidth =
        std::max(1, contentWidth - textX - MinimalMetrics::values.contentSidePadding - valueWidth - valueGap);

    const freeink::Icon* iconBitmap = iconForName(rowIcon(i), kFileBrowserIconSize);
    if (iconBitmap != nullptr) {
      const int iconY = centeredRowY(itemY, rowHeight, kFileBrowserIconSize);
      drawLucideIcon(renderer, *iconBitmap, iconX, iconY);
    }

    const int maxTitleLines = folderRow || !allowTwoLineTitles ? 1 : 2;
    auto lines = renderer.wrappedText(UI_10_FONT_ID, rowTitle(i).c_str(), textWidth, maxTitleLines);
    const int textBlockHeight = static_cast<int>(lines.size()) * lineHeight;
    int textY = centeredRowY(itemY, rowHeight, textBlockHeight);
    for (const auto& line : lines) {
      renderer.drawText(UI_10_FONT_ID, textX, textY, line.c_str(), true);
      textY += lineHeight;
    }

    if (!valueText.empty()) {
      const int valueY = centeredRowY(itemY, rowHeight, lineHeight);
      renderer.drawText(UI_10_FONT_ID, rect.x + contentWidth - MinimalMetrics::values.contentSidePadding - valueWidth,
                        valueY, valueText.c_str(), true);
    }

    if (rowDimmed && rowDimmed(i) && !selectedRow) {
      const int dimHeight = std::max(lineHeight, textBlockHeight);
      for (int py = itemY; py < itemY + dimHeight; py++) {
        for (int px = textX; px < textX + textWidth; px++) {
          if ((px + py) % 2 == 0) renderer.drawPixel(px, py, false);
        }
      }
    }
    itemY += rowHeight;
  }
}

void MinimalTheme::setHomeButtonHintSelection(const int selectedIndex) { homeButtonHintSelection = selectedIndex; }

namespace {
// R3 Menu (0.1.0-beta.1 report): rows like the Settings root, an icon, a title, a line
// saying what is behind it and a chevron, one row every 76 reference px from y 149.
constexpr int kR3MenuFirstRowTop = 149;
constexpr int kR3MenuRowStep = 76;

int r3MenuRowTop(const int row) {
  return OrbitInkTokens::r3(kR3MenuFirstRowTop) + row * OrbitInkTokens::r3(kR3MenuRowStep);
}

struct R3MenuRow {
  const freeink::Icon* icon;
  StrId subtitle;
};

R3MenuRow r3MenuRow(const UIIcon icon) {
  switch (icon) {
    case UIIcon::Folder:
      return {&ORBITINK_ICON(storage), StrId::STR_MENU_R3_FILES_SUB};
    case UIIcon::Plugins:
      return {&ORBITINK_ICON(grid), StrId::STR_MENU_R3_PLUGINS_SUB};
    case UIIcon::Chart:
      return {&ORBITINK_ICON(stats), StrId::STR_MENU_R3_STATS_SUB};
    case UIIcon::BookmarkIcon:
      return {&ORBITINK_ICON(annotations), StrId::STR_MENU_R3_SAVED_SUB};
    case UIIcon::Transfer:
      return {&ORBITINK_ICON(web), StrId::STR_MENU_R3_TRANSFER_SUB};
    case UIIcon::HomeLayout:
      return {&ORBITINK_ICON(layout), StrId::STR_MENU_R3_CUSTOMIZE_SUB};
    case UIIcon::Library:
      return {&ORBITINK_ICON(library), StrId::STR_MENU_R3_LIBRARY_SUB};
    case UIIcon::Settings:
      return {&ORBITINK_ICON(settings), StrId::STR_NONE_OPT};
    default:
      return {&ORBITINK_ICON(more), StrId::STR_NONE_OPT};
  }
}

int r3MenuVisibleRows(const GfxRenderer& renderer) {
  const int bottom = OrbitNavBar::top(renderer);
  int rows = 0;
  while (r3MenuRowTop(rows) + OrbitInkTokens::r3(kR3MenuRowStep) <= bottom) rows++;
  return std::max(1, rows);
}

Rect r3MenuRowRect(const GfxRenderer& renderer, const int row) {
  using namespace OrbitInkTokens;
  return Rect{kMargin, r3MenuRowTop(row) - r3(5), renderer.getScreenWidth() - 2 * kMargin, r3(kR3MenuRowStep)};
}

void drawR3Menu(const GfxRenderer& renderer, const int buttonCount, const int selectedIndex,
                const std::function<const char*(int index)>& buttonLabel,
                const std::function<UIIcon(int index)>& rowIcon) {
  using namespace OrbitInkTokens;
  using OrbitInkUi::Align;
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_MENU), tr(STR_MENU_R3_SUBTITLE));
  const int perPage = r3MenuVisibleRows(renderer);
  const int first = std::clamp(selectedIndex, 0, buttonCount - 1) / perPage * perPage;
  for (int i = first; i < std::min(buttonCount, first + perPage); ++i) {
    const int row = i - first;
    const int top = r3MenuRowTop(row);
    const auto at = [top](const int reference) { return top + r3(reference) - r3(kR3MenuFirstRowTop); };
    const R3MenuRow spec = r3MenuRow(rowIcon != nullptr ? rowIcon(i) : UIIcon::Folder);
    drawLucideIcon(renderer, *spec.icon, r3(28), at(169));
    const int textX = r3(70);
    const int textWidth = r3(480) - textX;
    const char* label = buttonLabel != nullptr ? buttonLabel(i) : "";
    if (spec.subtitle != StrId::STR_NONE_OPT) {
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, at(149), textWidth, r3Span(149, 33)}, at(173), label,
                           Align::Start, EpdFontFamily::BOLD);
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, at(184), textWidth, r3Span(184, 31)}, at(205),
                           I18N.get(spec.subtitle));
    } else {
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, at(149), textWidth, r3Span(149, 66)}, at(190), label,
                           Align::Start, EpdFontFamily::BOLD);
    }
    drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), width - r3(552) + r3(496), at(169));
    OrbitInkUi::drawRule(renderer, kMargin, at(218), width - 2 * kMargin);
    const Rect band = r3MenuRowRect(renderer, row);
    TouchRegistry::getInstance().add(band, i, TouchRegistry::Item);
    if (i == selectedIndex && InputFocus::focusVisible(gpio.hasTouch())) {
      renderer.drawRoundedRect(band.x - r3(4), band.y + r3(2), band.width + 2 * r3(4), band.height - r3(4), 2,
                               kButtonRadius, true);
    }
  }
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Home);
}
}  // namespace

Rect MinimalTheme::buttonMenuPanelRect(const GfxRenderer& renderer, const int buttonCount) {
  if (buttonCount <= 0) {
    return Rect{0, 0, 0, 0};
  }
  if (OrbitInkUi::chromeApplies()) {
    // The rows down to the navigation bar: a tap on the bar is not a tap outside the menu.
    const int top = r3MenuRowTop(0) - OrbitInkTokens::r3(5);
    return Rect{0, top, renderer.getScreenWidth(), renderer.getScreenHeight() - top};
  }
  return menuGrid(renderer, buttonCount).block;
}

const freeink::Icon* MinimalTheme::menuIcon(const UIIcon icon) {
  switch (icon) {
    case UIIcon::BookmarkIcon:  // Lyra draws its own ribbon instead
      return &icon_bookmark_32;
    case UIIcon::BookOrbit:
      return &icon_bookorbit_32;
    case UIIcon::HomeLayout:
      return &icon_home_layout_32;
    default:
      return iconForName(icon, kMenuIconSize);
  }
}

void MinimalTheme::drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                                   const char* btn4, const bool allowInvertedText) const {
  if (gpio.hasTouch()) {
    homeButtonHintSelection = -1;
    return;
  }

  const GfxRenderer::Orientation origOrientation = renderer.getOrientation();
  const bool invertText = allowInvertedText && origOrientation == GfxRenderer::Orientation::PortraitInverted;
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  const int pageHeight = renderer.getScreenHeight();
  const int screenWidth = renderer.getScreenWidth();
  constexpr int buttonWidth = 80;
  constexpr int smallButtonHeight = 15;
  constexpr int buttonHeight = MinimalMetrics::values.buttonHintsHeight;
  const int buttonY = MinimalMetrics::values.buttonHintsHeight + UITheme::getButtonHintsBottomInset(renderer);
  constexpr int textYOffset = 7;
  constexpr int x4ButtonPositions[] = {58, 146, 254, 342};
  constexpr int x3ButtonPositions[] = {65, 157, 291, 383};
  const int* buttonPositions = screenWidth > 500 ? x3ButtonPositions : x4ButtonPositions;
  const char* labels[] = {btn1, btn2, btn3, btn4};
  const int selectedIndex = homeButtonHintSelection;
  homeButtonHintSelection = -1;

  for (int i = 0; i < 4; i++) {
    const int x = UITheme::getHintSafeX(renderer, buttonPositions[i], buttonWidth);
    const bool hasLabel = labels[i] != nullptr && labels[i][0] != '\0';
    if (hasLabel) {
      TouchRegistry::getInstance().add(Rect{x, pageHeight - buttonY, buttonWidth, buttonHeight}, i,
                                       TouchRegistry::Button);
      const Color background = i == selectedIndex ? Color::LightGray : Color::White;
      renderer.fillRoundedRect(x, pageHeight - buttonY, buttonWidth, buttonHeight, kButtonCornerRadius, background);
      renderer.drawRoundedRect(x, pageHeight - buttonY, buttonWidth, buttonHeight, 1, kButtonCornerRadius, true, true,
                               false, false, true);
    } else if (labels[i] != nullptr) {
      // The caller restores the background when hints change; only cover the small marker.
      const int smallButtonY = pageHeight - smallButtonHeight - UITheme::getButtonHintsBottomInset(renderer);
      renderer.fillRoundedRect(x, smallButtonY, buttonWidth, smallButtonHeight, kButtonCornerRadius, Color::White);
      renderer.drawRoundedRect(x, smallButtonY, buttonWidth, smallButtonHeight, 1, kButtonCornerRadius, true, true,
                               false, false, true);
    }
  }

  renderer.setOrientation(invertText ? GfxRenderer::Orientation::PortraitInverted : GfxRenderer::Orientation::Portrait);
  const int textY =
      invertText ? UITheme::getButtonHintsBottomInset(renderer) + textYOffset : pageHeight - buttonY + textYOffset;

  for (int i = 0; i < 4; i++) {
    if (labels[i] != nullptr && labels[i][0] != '\0') {
      const int x = buttonPositions[invertText ? 3 - i : i];
      const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, labels[i]);
      const int textX = UITheme::getHintSafeX(renderer, x + (buttonWidth - 1 - textWidth) / 2, textWidth);
      renderer.drawText(SMALL_FONT_ID, textX, textY, labels[i]);
    }
  }

  renderer.setOrientation(origOrientation);
}

Rect MinimalTheme::getHomeCoverRect(const GfxRenderer& renderer) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int top = metrics.homeTopPadding + UITheme::getHeaderRect(renderer, 0).y - metrics.topPadding;
  const auto content =
      CalibratedThemeLayout::content(renderer, Rect{safe.x, top, safe.width, metrics.homeCoverTileHeight}, true);
  return coverImageRectForFrame(coverRectForScreen(renderer, content));
}

Rect MinimalTheme::getSleepCoverRect(const GfxRenderer& renderer, const bool statsSleep) {
  (void)statsSleep;
  const auto content = CalibratedThemeLayout::sleep(renderer, MinimalMetrics::values.homeTopPadding);
  return coverImageRectForFrame(coverRectForScreen(renderer, content));
}

void MinimalTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                       int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                       bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
                                       const BookReadingStats* stats, float progressPercent,
                                       const GlobalReadingStats* globalStats, const char* currentChapterTitle) const {
  (void)selectorIndex;
  (void)bufferRestored;
  (void)globalStats;
  (void)currentChapterTitle;

  const Rect content = CalibratedThemeLayout::content(renderer, rect, true);
  const Rect coverRect = coverRectForScreen(renderer, content);
  if (coverRect.width <= 0 || coverRect.height <= 0) return;
  if (recentBooks.empty()) {
    renderer.drawRoundedRect(coverRect.x, coverRect.y, coverRect.width, coverRect.height, 1, kCoverCornerRadius, true);

    const MinimalQuote& quote = kQuotes[selectedQuoteIndex()];
    constexpr int quotePadding = 18;
    const int textW = coverRect.width - quotePadding * 2;
    const int authorY = coverRect.y + coverRect.height - std::min(110, coverRect.height / 5);
    int lineY = coverRect.y + std::min(88, coverRect.height / 6);
    const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
    const int maxLines = std::max(0, std::min(6, (authorY - lineY - lineH) / lineH));
    auto lines =
        maxLines > 0 ? renderer.wrappedText(UI_12_FONT_ID, quote.text, textW, maxLines) : std::vector<std::string>{};
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, coverRect.x + quotePadding, lineY, line.c_str());
      lineY += lineH;
    }

    const auto author = renderer.truncatedText(UI_10_FONT_ID, quote.author, textW, EpdFontFamily::ITALIC);
    const int authorW = renderer.getTextWidth(UI_10_FONT_ID, author.c_str(), EpdFontFamily::ITALIC);
    renderer.drawText(UI_10_FONT_ID, coverRect.x + coverRect.width - quotePadding - authorW, authorY, author.c_str(),
                      true, EpdFontFamily::ITALIC);
    coverRendered = false;
    coverBufferStored = false;
    return;
  }

  if (!coverRendered) {
    drawBookCover(renderer, coverRect, recentBooks[0], Color::White);
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  TouchRegistry::getInstance().add(coverRect, 0, TouchRegistry::Cover);

  drawProgressBlock(renderer, coverRect, stats, progressPercent, false);
}

void MinimalTheme::drawSleepScreen(const GfxRenderer& renderer, const RecentBook& book, const BookReadingStats* stats,
                                   const float progressPercent, const bool inverted) const {
  renderer.clearScreen(inverted ? 0xFF : 0x00);

  const Rect contentRect = CalibratedThemeLayout::sleep(renderer, MinimalMetrics::values.homeTopPadding);
  const Rect coverRect = coverRectForScreen(renderer, contentRect);
  if (coverRect.width <= 0 || coverRect.height <= 0) return;
  drawBookCover(renderer, coverRect, book, inverted ? Color::White : Color::Black);
  drawProgressBlock(renderer, coverRect, stats, progressPercent, !inverted);
}

void MinimalTheme::drawStatsSleepScreen(const GfxRenderer& renderer, const RecentBook& book,
                                        const BookReadingStats* stats, const GlobalReadingStats* globalStats,
                                        const float progressPercent, const bool inverted) const {
  (void)globalStats;
  renderer.clearScreen(inverted ? 0xFF : 0x00);
  const Rect content = CalibratedThemeLayout::sleep(renderer, MinimalMetrics::values.homeTopPadding);
  const Rect coverRect = coverRectForScreen(renderer, content);
  if (coverRect.width <= 0 || coverRect.height <= 0) return;
  drawBookCover(renderer, coverRect, book, inverted ? Color::White : Color::Black);
  drawProgressBlock(renderer, coverRect, stats, progressPercent, !inverted);
}

void MinimalTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                                  const std::function<const char*(int index)>& buttonLabel,
                                  const std::function<UIIcon(int index)>& rowIcon) const {
  // The menu places itself in the screen's free space, the same way buttonMenuPanelRect()
  // reports it to HomeActivity's tap test, so the caller's rect is not used.
  (void)rect;

  if (buttonCount <= 0) {
    return;
  }
  if (OrbitInkUi::chromeApplies()) {
    drawR3Menu(renderer, buttonCount, selectedIndex, buttonLabel, rowIcon);
    return;
  }

  const MenuGrid grid = menuGrid(renderer, buttonCount);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !gpio.hasTouch(), false);
  // OrbitInk screens: R3's heading (display title) and card tiles (2 px, 8 px radius), as
  // on the Settings and Library roots. Other themes keep the small title and thin tiles.
  const bool chrome = OrbitInkUi::chromeApplies();
  const int titleY = chrome ? OrbitInkTokens::r3(74) - 17 : kTitleRowTop + UITheme::getTopStatusBarInset(renderer);
  if (chrome) {
    OrbitInkUi::drawHeading(renderer, tr(STR_MENU), nullptr, nullptr);
  } else {
    renderer.drawText(UI_12_FONT_ID, safe.x + kMargin, titleY, tr(STR_MENU), true, EpdFontFamily::BOLD);
  }
  const int tileFrame = chrome ? OrbitInkTokens::kFrame : 1;
  const int tileRadius = chrome ? OrbitInkTokens::r3(OrbitInkTokens::kCardRadius) : kTileRadius;

  const int pageItems = grid.pageItems();
  const int pages = (buttonCount + pageItems - 1) / pageItems;
  const int page = std::clamp(selectedIndex, 0, buttonCount - 1) / pageItems;
  if (pages > 1) {
    const int dotTop = titleY + 17 - kMenuDotRadius;
    const int dotSize = 2 * kMenuDotRadius + 1;
    int left = safe.x + safe.width - kMargin - dotSize;
    for (int i = pages - 1; i >= 0; i--, left -= kMenuDotPitch) {
      if (i == page) {
        renderer.fillRoundedRect(left, dotTop, dotSize, dotSize, kMenuDotRadius, Color::Black);
      } else {
        renderer.drawRoundedRect(left, dotTop, dotSize, dotSize, 1, kMenuDotRadius, true);
      }
    }
  }

  const auto scale = uiScaleSpec();
  freeink::ui::GfxRendererFrame<1> ui(renderer, scale.smallFontId, scale.bodyFontId, scale.titleFontId);
  freeink::ui::TextStyle labelText = uiThemeTokens(ui.target).bodyText;
  labelText.align = freeink::ui::TextAlign::Center;
  labelText.bold = true;
  labelText.maxLines = kMenuLabelLines;

  const int first = page * pageItems;
  for (int i = first; i < std::min(buttonCount, first + pageItems); ++i) {
    const Rect tile = menuTileRect(grid, buttonCount, i);
    TouchRegistry::getInstance().add(tile, i, TouchRegistry::Item);
    renderer.drawRoundedRect(tile.x, tile.y, tile.width, tile.height, tileFrame, tileRadius, true);
    if (i == selectedIndex) {
      renderer.drawRoundedRect(tile.x - kRingOutset, tile.y - kRingOutset, tile.width + 2 * kRingOutset,
                               tile.height + 2 * kRingOutset, kRingWidth, tileRadius + kRingOutset, true);
    }
    const char* label = buttonLabel != nullptr ? buttonLabel(i) : nullptr;
    drawMenuTileContent(renderer, ui.target, tile, label != nullptr ? label : "",
                        rowIcon != nullptr ? menuIcon(rowIcon(i)) : nullptr, labelText);
  }
}
