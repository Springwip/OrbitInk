#include "EpubReaderBookmarkListActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "AnnotationsR3.h"
#include "MappedInputManager.h"
#include "ReaderUtils.h"
#include "components/OrbitInkTokens.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"

namespace fui = freeink::ui;
namespace {
constexpr fui::ActionId ACTION_ROW = 1;
constexpr fui::ActionId ACTION_DELETE = 2;
}  // namespace

EpubReaderBookmarkListActivity::EpubReaderBookmarkListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("EpubReaderBookmarkList", renderer, mappedInput),
      bookmarks(BOOKMARKS.getBookmarks()),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void EpubReaderBookmarkListActivity::onEnter() {
  Activity::onEnter();
  focus.enter(mappedInput);
  selectedIndex = 0;
  topIndex = 0;
  visibleRows = 1;
  uiReady = false;
  r3 = AnnotationsR3::applies(renderer, mappedInput);
  r3ButtonFocus = false;
  if (r3) visibleRows = AnnotationsR3::rowsPerPage(renderer);
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &EpubReaderBookmarkListActivity::onRowEvent, this);
  app.on(ACTION_DELETE, &EpubReaderBookmarkListActivity::onDeleteEvent, this);
  app.setScreen(&EpubReaderBookmarkListActivity::listScreen, this);
  requestUpdate();
}

void EpubReaderBookmarkListActivity::onExit() { Activity::onExit(); }

void EpubReaderBookmarkListActivity::deleteSelectedBookmark() {
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  if (!BOOKMARKS.removeBookmarkAt(static_cast<size_t>(selectedIndex))) return;
  if (bookmarks.empty())
    selectedIndex = 0;
  else if (selectedIndex >= static_cast<int>(bookmarks.size()))
    selectedIndex = bookmarks.size() - 1;
  topIndex = followListSelection(selectedIndex, topIndex, visibleRows, static_cast<int>(bookmarks.size()));
  requestUpdate();
}

void EpubReaderBookmarkListActivity::showBookmarkDeletePopup() {
  swipeDelete.close();
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  confirmingDelete = true;
  const char* options[] = {tr(STR_CANCEL), tr(STR_DELETE)};
  confirmPopup.show(tr(STR_CONFIRM_DELETE_BOOKMARK), options, 2, 0, [this](const int optionIndex) {
    confirmingDelete = false;
    if (optionIndex == 1) deleteSelectedBookmark();
    requestUpdate();
  });
  confirmPopup.setPrimaryOptionIndex(1);
  requestUpdate();
}

void EpubReaderBookmarkListActivity::selectBookmark() {
  if (bookmarks.empty() || selectedIndex < 0 || selectedIndex >= static_cast<int>(bookmarks.size())) return;
  setResult(BookmarkResult{bookmarks[selectedIndex].spineIndex, bookmarks[selectedIndex].progress,
                           bookmarks[selectedIndex].paragraphIndex});
  finish();
}

void EpubReaderBookmarkListActivity::onDeleteEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (event.value < 0 || event.value != self->swipeDelete.index ||
      event.value >= static_cast<int>(self->bookmarks.size()))
    return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->showBookmarkDeletePopup();
}

void EpubReaderBookmarkListActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (event.value < 0 || event.value >= static_cast<int16_t>(self->bookmarks.size())) return;
  self->selectedIndex = event.value;
  if (event.longPress) {
    self->app.clearTapFlash();
    self->showBookmarkDeletePopup();
    return;
  }
  self->app.clearTapFlash();
  self->selectBookmark();
}

void EpubReaderBookmarkListActivity::loop() {
  RenderLock lock(*this);
  if (confirmPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (confirmingDelete) {
    confirmingDelete = false;
    requestUpdate();
    return;
  }
  if (handleR3Input()) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return;
  }
  // Landscape list only: the portrait page keeps its own mark (r3ButtonFocus).
  bool repaint = false;
  const bool focusOnly = !r3 && focus.update(mappedInput, repaint);
  if (repaint) requestUpdate();
  if (focusOnly) return;

  if (!bookmarks.empty() && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ReaderUtils::DELETE_HOLD_MS) {
    showBookmarkDeletePopup();
    return;
  }
  if (uiReady) {
    MappedInputManager::SwipeDir direction = MappedInputManager::SwipeDir::None;
    int sx = 0, sy = 0, ex = 0, ey = 0;
    if (mappedInput.wasSwipeWithPoints(direction, sx, sy, ex, ey)) {
      const bool hadReveal = swipeDelete.index >= 0;
      const bool horizontal = swipeDelete.swipe(app, direction, sx, sy, ACTION_ROW);
      if (horizontal || hadReveal) requestUpdate();
      if (horizontal) return;
    }
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      if (swipeDelete.dismissTap(app, snap, ACTION_DELETE)) {
        requestUpdate();
        return;
      }
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    selectBookmark();
    return;
  }
  const int total = static_cast<int>(bookmarks.size());
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int next = scrollListBy(topIndex, swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows,
                                  visibleRows, total);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
    return;
  }
  const auto move = [this, total](const int next) {
    swipeDelete.close();
    r3ButtonFocus = true;
    selectedIndex = next;
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, total);
    requestUpdate();
  };
  buttonNavigator.onNextRelease([this, total, &move] { move(ButtonNavigator::nextIndex(selectedIndex, total)); });
  buttonNavigator.onPreviousRelease(
      [this, total, &move] { move(ButtonNavigator::previousIndex(selectedIndex, total)); });
  buttonNavigator.onNextContinuous(
      [this, total, &move] { move(ButtonNavigator::nextPageIndex(selectedIndex, total, visibleRows)); });
  buttonNavigator.onPreviousContinuous(
      [this, total, &move] { move(ButtonNavigator::previousPageIndex(selectedIndex, total, visibleRows)); });
}

void EpubReaderBookmarkListActivity::provideRow(void* user, const uint16_t index, fui::ListItem& item) {
  auto* self = static_cast<EpubReaderBookmarkListActivity*>(user);
  if (index >= self->bookmarks.size()) return;
  const Bookmark& bookmark = self->bookmarks[index];
  snprintf(self->rowProgress, sizeof(self->rowProgress), "%d\xC2\xA0%%",
           static_cast<int>(std::lround(bookmark.progress * 100.0)));
  item.label = bookmark.snippet[0] != '\0'
                   ? bookmark.snippet
                   : (bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER));
  if (bookmark.snippet[0] != '\0') {
    item.subtitle = bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER);
  }
  item.value = self->rowProgress;
  item.actionValue = static_cast<int16_t>(index);
}

void EpubReaderBookmarkListActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<EpubReaderBookmarkListActivity*>(user)->buildListScreen(screen);
}

void EpubReaderBookmarkListActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::listTop(renderer, mappedInput, safe.y)),
                                 static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                 static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                 static_cast<int16_t>(safe.x)});
  if (bookmarks.empty()) {
    screen.centeredText(tr(STR_NO_BOOKMARKS), screen.theme().bodyText);
    return;
  }
  fui::ListProps props;
  props.rowProvider = &EpubReaderBookmarkListActivity::provideRow;
  props.rowProviderCtx = this;
  props.count = static_cast<uint16_t>(bookmarks.size());
  props.selectedIndex = focus.index(selectedIndex);
  const auto reveal = swipeDelete.reveal(ACTION_DELETE);
  props.reveal = &reveal;
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
  props.valueInset = 8;
  const fui::Rect bounds = screen.body();
  const auto rows = configureUiList(props, screen.theme(), bounds, UiListRowType::WithSubtitle);
  visibleRows = rows > 0 ? rows : 1;
  topIndex = scrollListBy(topIndex, 0, visibleRows, static_cast<int>(bookmarks.size()));
  props.topIndex = static_cast<uint16_t>(topIndex);
  screen.list(props);
}

bool EpubReaderBookmarkListActivity::handleR3Input() {
  if (!r3) return false;
  const int total = static_cast<int>(bookmarks.size());
  const int listed = std::max(0, std::min(visibleRows, total - topIndex));
  int x = 0;
  int y = 0;
  int row = -1;
  if (total > 0 && mappedInput.isScreenTouchLongPress(x, y, ReaderUtils::DELETE_HOLD_MS) &&
      AnnotationsR3::hitTest(renderer, x, y, listed, false, row) == AnnotationsR3::Hit::Row) {
    // Hold a row to delete it (with confirmation), as in the list it replaces.
    mappedInput.suppressNextTouchTap();
    selectedIndex = topIndex + row;
    showBookmarkDeletePopup();
    return true;
  }
  if (mappedInput.wasScreenTapped(x, y)) {
    r3ButtonFocus = false;
    switch (AnnotationsR3::hitTest(renderer, x, y, listed, total == 0, row)) {
      case AnnotationsR3::Hit::Back: {
        ActivityResult result;
        result.isCancelled = true;
        setResult(std::move(result));
        finish();
        break;
      }
      case AnnotationsR3::Hit::Clippings:
        setResult(AnnotationsNavRequest{AnnotationsNavRequest::Action::OpenClippings});
        finish();
        break;
      case AnnotationsR3::Hit::ReturnToBook:
        setResult(AnnotationsNavRequest{AnnotationsNavRequest::Action::ReturnToBook});
        finish();
        break;
      case AnnotationsR3::Hit::Chapters:
        setResult(AnnotationsNavRequest{AnnotationsNavRequest::Action::OpenChapters});
        finish();
        break;
      case AnnotationsR3::Hit::Row:
        selectedIndex = topIndex + row;
        selectBookmark();
        break;
      default:
        break;
    }
    return true;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int next = scrollListBy(topIndex, swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows,
                                  visibleRows, total);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
    return true;
  }
  return false;
}

void EpubReaderBookmarkListActivity::renderR3() {
  const int total = static_cast<int>(bookmarks.size());
  AnnotationsR3::drawFrame(renderer, AnnotationsR3::Tab::Bookmarks, total > 0);
  if (total == 0) {
    AnnotationsR3::drawEmpty(renderer, AnnotationsR3::Tab::Bookmarks);
  } else {
    visibleRows = AnnotationsR3::rowsPerPage(renderer);
    topIndex = scrollListBy(topIndex, 0, visibleRows, total);
    char subtitle[sizeof(Bookmark::snippet) + 16];
    for (int slot = 0; slot < visibleRows && topIndex + slot < total; slot++) {
      const Bookmark& bookmark = bookmarks[topIndex + slot];
      const int percent = static_cast<int>(std::lround(bookmark.progress * 100.0));
      if (bookmark.snippet[0] != '\0') {
        snprintf(subtitle, sizeof(subtitle), "%d\xC2\xA0%% \xC2\xB7 %s", percent, bookmark.snippet);
      } else {
        snprintf(subtitle, sizeof(subtitle), "%d\xC2\xA0%%", percent);
      }
      AnnotationsR3::drawRow(renderer, slot, ORBITINK_ICON(bookmark),
                             bookmark.chapterTitle[0] != '\0' ? bookmark.chapterTitle : tr(STR_UNKNOWN_CHAPTER),
                             subtitle, r3ButtonFocus && topIndex + slot == selectedIndex);
    }
    AnnotationsR3::drawPageIndicator(renderer, topIndex / visibleRows, (total + visibleRows - 1) / visibleRows);
  }
  if (confirmPopup.processRender(renderer, mappedInput)) return;
  renderer.displayBuffer();
}

void EpubReaderBookmarkListActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (r3) {
    renderR3();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_BOOKMARKS), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_BOOKMARKS), nullptr, true);
  }
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  if (confirmPopup.processRender(renderer, mappedInput)) return;
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)),
                                            bookmarks.empty() ? "" : tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
