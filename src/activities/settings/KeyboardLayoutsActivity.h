#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <atomic>

#include "activities/Activity.h"
#include "activities/util/KeyboardLayoutSet.h"
#include "components/RedrawTouchQueue.h"
#include "util/ButtonNavigator.h"
#include "util/ListFocus.h"

class KeyboardLayoutsActivity final : public Activity {
#ifdef SIMULATOR
  friend struct ListFocusSmokeTest;
#endif
  using UiApp = freeink::ui::FreeInkApp<16, 4>;

 public:
  KeyboardLayoutsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;
  uint16_t workingMask = 0;
  bool edited = false;

  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};
  RedrawTouchQueue redrawTouches;  // taps during a redraw (main loop only)
  ListFocus focus;                 // no focus ring until a button is used on a touch device
  int visibleRows = 1;
  int topIndex = 0;
  freeink::ui::ListItem rowItems[keyboard_layouts::COUNT]{};

  bool isLocked(uint8_t index) const;
  void toggleSelected();
  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
};
