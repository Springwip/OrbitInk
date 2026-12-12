// R3 05-reader: the reading panel over the lower page, with the BookOrbit theme on touch.
#include <CrossInkHalFrontlight.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "EpubReaderDrawerActivity.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace fui = freeink::ui;
using namespace OrbitInkTokens;

namespace {
using R3Panel = EpubReaderDrawerActivity;
constexpr int kActionCount = 8;
constexpr int kPanelRef = 320;  // reader-panel top on the A4; the Metalio keeps it 448 above the bottom

fui::Rect toUi(const Rect& rect) {
  return fui::Rect{static_cast<int16_t>(rect.x), static_cast<int16_t>(rect.y), static_cast<int16_t>(rect.width),
                   static_cast<int16_t>(rect.height)};
}
}  // namespace

int EpubReaderDrawerActivity::r3PanelTop() const { return renderer.getScreenHeight() - r3(768) + r3(kPanelRef); }

bool EpubReaderDrawerActivity::r3ActionAvailable(const R3Action action) const {
  switch (action) {
    case R3Action::Light:
      return Frontlight.present();
    case R3Action::Bookmarks:
      return hasBookmarks;
    case R3Action::Dictionary:
      return hasDictionary;
    default:
      return true;
  }
}

void EpubReaderDrawerActivity::showR3Panel(const bool shown) {
  r3PanelShown = shown;
  state.pane = ReaderDrawerPane::Root;
  state.selectedIndex = 0;
  state.paneTopIndex = 0;
  // The panel and the tabbed sheet differ in height: repaint the page the taller one hid.
  activityManager.restoreBackdropBehindCurrentOverlay();
  requestUpdate();
}

void EpubReaderDrawerActivity::activateR3(const R3Action action) {
  if (!r3ActionAvailable(action)) return;
  switch (action) {
    case R3Action::Font:
      showR3Panel(false);
      changeTab(ReaderDrawerTab::Font);
      return;
    case R3Action::Layout:
      showR3Panel(false);
      changeTab(ReaderDrawerTab::Layout);
      return;
    case R3Action::More:
      showR3Panel(false);
      changeTab(ReaderDrawerTab::More);
      return;
    case R3Action::Light:
      closeAndReturn(false, EpubReaderMenuAction::OPEN_LIGHT_PANEL, false);
      return;
    case R3Action::Refresh:
      closeAndReturn(false, EpubReaderMenuAction::REFRESH_SCREEN, false);
      return;
    case R3Action::Chapters:
      activateRow(RowId::SelectChapter);
      return;
    case R3Action::Bookmarks:
      activateRow(RowId::ViewBookmarks);
      return;
    case R3Action::Dictionary:
      activateRow(RowId::Lookup);
      return;
    case R3Action::Sync:
      // BookOrbit, the fork's provider; the reader reports a missing account itself. On
      // touch the drawer has no sync rows (the light panel carries them).
      closeAndReturn(false, EpubReaderMenuAction::BOOKORBIT_SYNC, false);
      return;
    case R3Action::Close:
    case R3Action::Count:
      closeAndReturn(true);
      return;
  }
}

void EpubReaderDrawerActivity::onR3Event(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderDrawerActivity*>(user);
  self->app.clearTapFlash();
  if (event.value < 0 || event.value >= static_cast<int16_t>(R3Action::Count)) return;
  self->activateR3(static_cast<R3Action>(event.value));
}

bool EpubReaderDrawerActivity::handleR3ButtonInput() {
  // Focus order (05-reader hit map): Close, the eight actions, then More.
  static constexpr R3Action kOrder[] = {
      R3Action::Close,    R3Action::Font,      R3Action::Layout,     R3Action::Light, R3Action::Refresh,
      R3Action::Chapters, R3Action::Bookmarks, R3Action::Dictionary, R3Action::Sync,  R3Action::More};
  constexpr int count = static_cast<int>(sizeof(kOrder) / sizeof(kOrder[0]));
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    closeAndReturn(true);
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (r3Focus >= 0 && r3Focus < count) activateR3(kOrder[r3Focus]);
    return true;
  }
  bool moved = false;
  buttonNavigator.onNextRelease([&] {
    int next = r3Focus;
    for (int i = 0; i < count; i++) {
      next = (next + 1) % count;
      if (r3ActionAvailable(kOrder[next])) break;
    }
    r3Focus = static_cast<int8_t>(next);
    moved = true;
  });
  buttonNavigator.onPreviousRelease([&] {
    int next = r3Focus < 0 ? 0 : r3Focus;
    for (int i = 0; i < count; i++) {
      next = (next + count - 1) % count;
      if (r3ActionAvailable(kOrder[next])) break;
    }
    r3Focus = static_cast<int8_t>(next);
    moved = true;
  });
  if (moved) requestUpdate();
  return moved;
}

void EpubReaderDrawerActivity::buildR3Panel(UiApp::ScreenType& screen) {
  const int width = renderer.getScreenWidth();
  const int top = r3PanelTop();
  const auto at = [top](const int ref) { return top + r3(ref) - r3(kPanelRef); };
  drawerHandleRect = {};

  // The page above stays visible; a tap on it closes the panel.
  screen.frame().hit(fui::Rect{0, 0, static_cast<int16_t>(width), static_cast<int16_t>(top)}, ACTION_DISMISS, 0,
                     fui::InputTouch);
  renderer.fillRect(0, top, width, renderer.getScreenHeight() - top, false);
  renderer.fillRect(0, top, width, kRule);

  // Title, then More (every other drawer tab) and Close in the 76 x 76 boxes at the right.
  OrbitInkUi::drawText(renderer, DISPLAY_FONT_ID, Rect{kMargin, at(330), r3Span(24, 340), r3Span(330, 70)}, at(376),
                       tr(STR_READER_PANEL_TITLE), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  static constexpr R3Action kOrder[] = {
      R3Action::Close,    R3Action::Font,      R3Action::Layout,     R3Action::Light, R3Action::Refresh,
      R3Action::Chapters, R3Action::Bookmarks, R3Action::Dictionary, R3Action::Sync,  R3Action::More};
  const auto focused = [this](const R3Action action) { return r3Focus >= 0 && kOrder[r3Focus] == action; };
  const auto focusRing = [this](const Rect& rect) {
    renderer.drawRoundedRect(rect.x - 4, rect.y - 4, rect.width + 8, rect.height + 8, 3, kButtonRadius + 4, true);
  };
  const Rect close{width - r3(552) + r3(452), at(322), kAction, kAction};
  const Rect more{close.x - kAction, close.y, kAction, kAction};
  drawLucideIcon(renderer, ORBITINK_ICON(close), close.x + (kAction - kIcon) / 2, at(346));
  drawLucideIcon(renderer, ORBITINK_ICON(more), more.x + (kAction - kIcon) / 2, at(346));
  screen.frame().hit(toUi(close), ACTION_R3, static_cast<int16_t>(R3Action::Close), fui::InputTouch);
  screen.frame().hit(toUi(more), ACTION_R3, static_cast<int16_t>(R3Action::More), fui::InputTouch);
  if (focused(R3Action::Close)) focusRing(close);
  if (focused(R3Action::More)) focusRing(more);

  // Eight actions, two columns of 246 x 76 every 80 from y 406.
  struct Item {
    R3Action action;
    StrId label;
    const freeink::Icon& icon;
  };
  const Item items[kActionCount] = {
      {R3Action::Font, StrId::STR_READER_PANEL_FONT, ORBITINK_ICON(font)},
      {R3Action::Layout, StrId::STR_READER_PANEL_LAYOUT, ORBITINK_ICON(layout)},
      {R3Action::Light, StrId::STR_READER_PANEL_LIGHT, ORBITINK_ICON(light)},
      {R3Action::Refresh, StrId::STR_READER_PANEL_REFRESH, ORBITINK_ICON(refresh)},
      {R3Action::Chapters, StrId::STR_READER_PANEL_CHAPTERS, ORBITINK_ICON(chapters)},
      {R3Action::Bookmarks, StrId::STR_READER_PANEL_BOOKMARKS, ORBITINK_ICON(bookmark)},
      {R3Action::Dictionary, StrId::STR_READER_PANEL_DICTIONARY, ORBITINK_ICON(dictionary)},
      {R3Action::Sync, StrId::STR_READER_PANEL_SYNC, ORBITINK_ICON(sync)},
  };
  for (int i = 0; i < kActionCount; i++) {
    const int refX = i % 2 == 0 ? 24 : 282;
    const int refY = 406 + 80 * (i / 2);
    const Rect box{width - r3(552) + r3(refX), at(refY), r3Span(refX, 246), r3Span(refY, 76)};
    const bool available = r3ActionAvailable(items[i].action);
    if (available) {
      renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kButtonRadius, true);
      screen.frame().hit(toUi(box), ACTION_R3, static_cast<int16_t>(items[i].action), fui::InputTouch);
    } else {
      // Not on this reader or this book: a dotted outline, no action (R3 "disable").
      for (int x = box.x + kButtonRadius; x < box.x + box.width - kButtonRadius; x += 4) {
        renderer.fillRect(x, box.y, 2, kFrame);
        renderer.fillRect(x, box.y + box.height - kFrame, 2, kFrame);
      }
      for (int y = box.y + kButtonRadius; y < box.y + box.height - kButtonRadius; y += 4) {
        renderer.fillRect(box.x, y, kFrame, 2);
        renderer.fillRect(box.x + box.width - kFrame, y, kFrame, 2);
      }
    }
    if (focused(items[i].action)) focusRing(box);
    drawLucideIcon(renderer, items[i].icon, box.x + r3(14), box.y + r3(25));
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID,
                         Rect{box.x + r3(48), box.y + r3(4), box.width - r3(48) - r3(10), r3Span(refY + 4, 68)},
                         box.y + r3(44), I18N.get(items[i].label), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  }

  char position[64];
  snprintf(position, sizeof(position), tr(STR_READER_PANEL_POSITION_FORMAT),
           percent / 100);  // percent is in hundredths
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{kMargin, at(733), width - 2 * kMargin, r3Span(733, 30)}, at(754),
                       position, OrbitInkUi::Align::Center, EpdFontFamily::BOLD);
}
