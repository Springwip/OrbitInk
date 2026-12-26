#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>
#include <SyncLogEntry.h>

#include <memory>

#include "activities/Activity.h"
#include "components/MenuPage.h"
#include "util/ButtonNavigator.h"

// Settings > System > Diagnostics > Sync History: the last BookOrbit sync
// requests from /.orbitink/sync.log, newest first, as what was done and how it ended.
// Read-only; the log itself is written by the sync client (lib/SyncLog).
class SyncHistoryActivity final : public Activity {
 public:
  SyncHistoryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  uint32_t screenKey() const override { return screenKeyOf(topIndex); }

  static constexpr int MAX_ENTRIES = 60;

 private:
  using UiApp = freeink::ui::FreeInkApp<1, 1>;
  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  // Heap, onEnter to onExit: 60 entries are ~6 KB, too much for a member of every
  // instance of a screen that is rarely open.
  std::unique_ptr<SyncLogEntry[]> entries;
  int count = 0;
  int topIndex = 0;
  int visibleRows = 1;
  int listBottom = 0;
  int previousTop = 0;  // the page before this one: rows differ in height
  char labelBuffer[96]{};
  char subtitleBuffer[96]{};

  void load();
  void formatDetail(const SyncLogEntry& entry, bool withResult);
  void renderPage();
  void describe(const SyncLogEntry& entry, MenuPage::Row& row);
  int pageRows(int first, int room);
  static void screen(UiApp::ScreenType& screen, void* user);
  static void provideRow(void* user, uint16_t index, freeink::ui::ListItem& item);
};
