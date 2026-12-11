#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UITheme.h"
#include "diagnostics/Diagnostics.h"
#include "util/ButtonNavigator.h"

// Settings > System > Diagnostics > Diagnostics Center: the state the journal, the
// device and BookOrbit sync are in, and the benchmark, report and clean-up actions.
// Built on the About screen's list so it pages, scales and takes touch the same way.
class DiagnosticsActivity final : public Activity {
 public:
  DiagnosticsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool allowGlobalHomeSwipeGesture() const override { return !actionsPopup.isActive(); }

 private:
  using UiApp = freeink::ui::FreeInkApp<1, 1>;
  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  Diagnostics::Snapshot snapshot;
  Diagnostics::BenchResult bench;  // parsed from bench.csv, or this visit's run
  bool benchKnown = false;
  char valueBuffer[112]{};
  OptionPopup actionsPopup;
  bool uiReady = false;
  bool fullRefreshNext = false;
  int pendingAction = 0;                   // run on the next loop(), after the "working" popup is on screen
  StrId status = StrId::STR_DIAG_ACTIONS;  // hint label: "Actions", or "Working" while one runs
  StrId result = StrId::STR_DIAG_ACTIONS;  // outcome of the last action, shown once hasResult is set
  bool hasResult = false;
  int topIndex = 0;
  int visibleRows = 1;
  Rect summary{};  // the four figure tiles over the list, set while laying out the screen

  void drawSummary() const;

  void refreshSnapshot();
  void chooseAction();
  void runAction(int index);
  static void onActions(const freeink::ui::ActionEvent& event, void* user);
  static void screen(UiApp::ScreenType& screen, void* user);
  static void provideRow(void* user, uint16_t index, freeink::ui::ListItem& item);
};
