#pragma once

#include <Icon.h>

#include <cstdint>

#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// R3 09-annotations, shared by the bookmark and clipping lists: one "Annotations" screen with
// a segment per type this firmware keeps (R3's Highlights segment is hidden: a clipping is
// this reader's highlight, and BookOrbit syncs it as one). Reference coordinates are the A4's
// pixels; the rows and the Return to book button follow the R3 geometry, the Metalio's extra
// height holds more rows.
namespace AnnotationsR3 {
enum class Tab : uint8_t { Bookmarks, Clippings, Chapters };

enum class Hit : uint8_t { None, Back, Bookmarks, Clippings, ReturnToBook, Row, Chapters };

// Opened from the reader (beta.4 "Sommaire" mockup), the screen is the book's: its title in
// the serif, three tabs (Chapters, Bookmarks, Notes) and the reading position at the foot
// instead of Return to book. The reader sets this before opening a list and the saved-items
// Home clears it. No heap: the title is copied into a fixed buffer.
void setReaderContext(const char* bookTitle, int permille, uint32_t page, uint32_t pageCount);
void clearReaderContext();
bool inReader();

// The chapter rows (reader only): one line each, the title and its stable page.
int chapterRowsPerPage(const GfxRenderer& renderer);
void drawChapterRow(const GfxRenderer& renderer, int slot, const char* title, int level, uint32_t page, bool current,
                    bool focused);
// The slot under (x, y), or -1.
int chapterRowAt(const GfxRenderer& renderer, int x, int y, int listed);

// The BookOrbit theme on a portrait touch reader.
bool applies(const GfxRenderer& renderer, const MappedInputManager& mappedInput);

// Status band, back arrow, title, the two segments and, when `withReturnButton`, the
// Return to book button at the bottom.
void drawFrame(const GfxRenderer& renderer, Tab active, bool withReturnButton);
// How many rows fit between the segments and the Return to book button.
int rowsPerPage(const GfxRenderer& renderer);
// One row (R3 annotation0: icon, title, one-line subtitle, chevron, rule under it), at
// `slot` from the top of the page; `focused` outlines it for button navigation.
void drawRow(const GfxRenderer& renderer, int slot, const freeink::Icon& icon, const char* title, const char* subtitle,
             bool focused);
// The page position ("2/3") over the rows' right edge when there is more than one page.
void drawPageIndicator(const GfxRenderer& renderer, int page, int pageCount);
// The empty state (R3 09-annotations-empty); returns its Return to book button.
Rect drawEmpty(const GfxRenderer& renderer, Tab tab);

// What a tap at (x, y) reaches; `row` gets the slot when it is a row. `listed` rows exist
// on this page; `empty` is the empty state (its button replaces the bottom one).
Hit hitTest(const GfxRenderer& renderer, int x, int y, int listed, bool empty, int& row, Tab tab = Tab::Bookmarks);
}  // namespace AnnotationsR3
