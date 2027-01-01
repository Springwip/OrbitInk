#pragma once

#include <FreeInkUIGfxRenderer.h>
#include <I18n.h>

#include <atomic>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/RedrawTouchQueue.h"
#include "components/UiAppSizes.h"
#include "util/ButtonNavigator.h"
#include "util/ListFocus.h"

struct SavedBookEntry {
  std::string bookTitle;
  std::string bookAuthor;
  std::string bookPath;
  std::string bookType;
  uint16_t bookmarkCount = 0;
  uint16_t clippingCount = 0;
};

class SavedItemsHomeActivity final : public Activity {
#ifdef SIMULATOR
  friend struct ListFocusSmokeTest;
#endif
 public:
  SavedItemsHomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(topIndex); }

 private:
#ifdef SIMULATOR
  friend struct BookmarkListSmokeTest;
#endif
  std::vector<SavedBookEntry> books;
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;
  bool longPressOpenHandled = false;
  using UiApp = ScreenUiApp;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};
  RedrawTouchQueue redrawTouches;  // taps during a redraw (main loop only)
  ListFocus focus;                 // no focus ring until a button is used on a touch device
  int visibleRows = 1;
  int topIndex = 0;

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);

  void reloadSavedBooks();
  void openSavedItems(int bookIndex);
  void confirmClear(const SavedBookEntry& entry, StrId action);
  bool handleAnnotationsNav(const ActivityResult& result, const SavedBookEntry& entry);
  void openBookmarkList(const SavedBookEntry& entry);
  void openClippingList(const SavedBookEntry& entry);
  void showSavedKindMenu(int bookIndex);
  void showSavedBookActionMenu(int bookIndex, bool ignoreInitialConfirmRelease);
};
