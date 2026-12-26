#pragma once

#include <Icon.h>

#include <cstdint>
#include <string>

#include "components/themes/BaseTheme.h"

class GfxRenderer;

// The full-page menu every list of actions or choices shares: the status band, the back arrow
// and the serif title, then rows (icon, bold label, small value, chevron, rule), with small
// group labels between them when the list has groups. It turns by whole rows and has no
// navigation bar. OptionPopup, OptionSelectionActivity, the Home menu and the reader's
// "More actions" pages draw it; each keeps its own input handling and asks here for rectangles.
namespace MenuPage {
// The OrbitInk chrome in portrait; elsewhere the callers keep their dialog or plain list.
bool applies(const GfxRenderer& renderer);

struct Row {
  const char* label = "";
  const char* value = nullptr;
  const freeink::Icon* icon = nullptr;
  const char* detail = nullptr;  // a small second line under the label (in a detailRowHeight() rectangle)
  bool enabled = true;
  bool chevron = true;
  bool strongValue = true;  // a state such as "Active" in bold; a plain value is not
};

// The list's rows and where they may go. Bit i of `groups`: row i starts a group, under a label.
struct List {
  int count = 0;
  int top = 0;
  int bottom = 0;
  uint32_t groups = 0;

  bool startsGroup(const int row) const { return row >= 0 && row < 32 && ((groups >> row) & 1u) != 0; }
};

int rowHeight();
int detailRowHeight();
// The same row, taller when its detail needs a second line.
int detailRowHeight(const GfxRenderer& renderer, const Row& row);
int contentTop();
// `noteLines` small lines under it, `footer` for a row of
// buttons at the foot.
List makeList(const GfxRenderer& renderer, int count, uint32_t groups = 0, int noteLines = 0, bool footer = false);
// How many rows fit from `first` (one at least when there is any).
int visibleRows(const List& list, int first);
// Row `row` on a page starting at `first`; its group label is above this rectangle.
Rect rowRect(const GfxRenderer& renderer, const List& list, int first, int row);
// The page after or before the one at `first`; `first` itself at either end.
int turnPage(const List& list, int first, bool forward);
// The nearest first row that shows `row` whole.
int firstShowing(const List& list, int first, int row);
// A first row after which the page is as full as it can be.
int clampFirst(const List& list, int first);

void drawHeader(const GfxRenderer& renderer, const char* title);
// Small text lines under the title: what the list is about or what a choice needs.
int noteLineCount(const GfxRenderer& renderer, const std::string& note);
void drawNote(const GfxRenderer& renderer, const std::string& note);
int noteBaseline();
// A line under the title, such as the network of a transfer page: the note on a menu page, the
// theme's sub-header elsewhere. Returns the top of what follows it.
int drawSubtitle(const GfxRenderer& renderer, const Rect& safe, const std::string& text);
void drawGroup(const GfxRenderer& renderer, const Rect& row, const char* label);
void drawRow(const GfxRenderer& renderer, const Rect& rect, const Row& row, bool focused = false);
// The font small values are set in: the row values, the figures between step buttons.
int valueFont();
// The 2 px rail at the right edge, only when the list has more rows than the page.
void drawRail(const GfxRenderer& renderer, const List& list, int first);

// Two buttons at the foot of a list: cancel, then save.
Rect footerRect(const GfxRenderer& renderer, int button);

// The confirmation page: the question in the serif, the detail under it, then the quiet
// action at the left and the main one, solid, at the right (stacked when they do not fit).
struct Confirmation {
  const char* heading = "";
  const char* question = "";
  const char* detail = "";
  const char* primary = "";
  const char* secondary = nullptr;  // none: one button only
};
struct ConfirmationRects {
  Rect frame;
  Rect question;
  Rect detail;
  Rect primary;
  Rect secondary;
};
ConfirmationRects confirmationRects(const GfxRenderer& renderer, const Confirmation& content);
// `focus`: 1 the primary action, 0 the secondary one, -1 none.
void drawConfirmation(const GfxRenderer& renderer, const Confirmation& content, int focus);

// `safe` brought in to the side margins every page shares; the theme's own padding where no menu page applies.
Rect column(const GfxRenderer& renderer, const Rect& safe);

// The back arrow's touch box.
Rect backRect();
}  // namespace MenuPage
