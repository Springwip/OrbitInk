#pragma once

#include <FreeInkUIGfxRenderer.h>

#include "activities/Activity.h"
#include "components/RedrawTouchQueue.h"
#include "components/UiAppSizes.h"
#include "util/ButtonNavigator.h"

class LibrarySettingsActivity final : public Activity {
 public:
  LibrarySettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  using UiApp = ScreenUiApp;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  ButtonNavigator buttonNavigator;
  freeink::ui::ListNav listNav;
  int selection = 0;
  int topIndex = 0;
  bool showSelection = true;
  std::atomic<bool> uiReady{false};  // written by the render task
  RedrawTouchQueue redrawTouches;    // taps during a redraw (main loop only)
  bool ignoreConfirmRelease = false;

  static void screen(UiApp::ScreenType& screen, void* user);
  static void onRow(const freeink::ui::ActionEvent& event, void* user);
  static void provideRow(void* user, uint16_t row, freeink::ui::ListItem& item);
  void buildScreen(UiApp::ScreenType& screen);
  void toggle(int row);
};
