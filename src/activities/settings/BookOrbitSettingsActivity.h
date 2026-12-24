#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <atomic>
#include <cstdint>

#include "activities/Activity.h"
#include "components/RedrawTouchQueue.h"
#include "util/ButtonNavigator.h"

/**
 * Submenu for BookOrbit Sync settings.
 * Shows username, password, server URL, and an authenticate option.
 *
 * Unlike KOReaderSettingsActivity there is no document-matching toggle: BookOrbit
 * always identifies documents by the binary partial-MD5 hash.
 */
class BookOrbitSettingsActivity final : public Activity {
 public:
  // `startRow`: a row to open on, shown focused (the hub's menu points at one of them).
  explicit BookOrbitSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int startRow = 0);
  static constexpr int kAccountRow = 0;
  static constexpr int kDownloadFolderRow = 5;
  static constexpr int kSyncPolicyRow = 6;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
#ifdef SIMULATOR
  int simulatorTopIndex() const { return topIndex; }
  // More rows than one page shows (the A4; the Metalio's taller screen holds them all).
  bool simulatorOverflows() const { return listNav.pageRowsFor(rowCount()) < rowCount(); }
#endif

 private:
  // FreeInkApp hosts the settings list (themed rows, touch routing); the
  // header stays on GUI.drawHeader for the battery indicator.
  using UiApp = freeink::ui::FreeInkApp<12, 4>;

  ButtonNavigator buttonNavigator;

  const int startRow;
  size_t selectedIndex = 0;
  bool focusShown = true;  // false until a button press on a page opened by touch

  freeink::ui::GfxRendererTarget uiTarget;  // must precede `app`: the app holds a reference to it
  UiApp app;
  // render() rebuilds the app's interaction table; loop() only routes touch
  // snapshots against it while this is true (the two run on different tasks).
  std::atomic<bool> uiReady{false};
  RedrawTouchQueue redrawTouches;  // taps during a redraw (main loop only)
  int visibleRows = 1;             // rows per page at the current scale; set by the screen builder
  int topIndex = 0;                // viewport scroll position, decoupled from the selection
  freeink::ui::ListNav listNav;    // render-owned viewport: swipes page it, buttons follow the focus

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);

  void handleSelection();
  int rowCount() const;
};
