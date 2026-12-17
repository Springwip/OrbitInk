#ifdef SIMULATOR
// --redraw-touches (beta.3 n° 42, TQ-w): every screen wired to RedrawTouchQueue keeps a tap
// made while it redraws and replays it once drawn. For each screen: open it, let it draw,
// find a control in its published table, hold its routing closed as during a redraw
// (RedrawTouchQueue::SimulatorProbe), tap the control, check that nothing was routed and
// that the press and release were queued, then open routing and check both are replayed.
#include "RedrawTouchSmokeTest.h"

#include <Arduino.h>
#include <Epub/FootnoteEntry.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "activities/ActivityManager.h"
#include "activities/home/FileBrowserActivity.h"
#include "activities/network/NearbyBookTransferActivity.h"
#include "activities/network/NetworkModeSelectionActivity.h"
#include "activities/plugins/PluginCatalogActivity.h"
#include "activities/reader/ControlsOptionsActivity.h"
#include "activities/reader/DictionarySuggestionsActivity.h"
#include "activities/reader/EpubReaderFootnotesActivity.h"
#include "activities/reader/EpubReaderPercentSelectionActivity.h"
#include "activities/reader/LookedUpWordsActivity.h"
#include "activities/settings/AboutActivity.h"
#include "activities/settings/BookOrbitSettingsActivity.h"
#include "activities/settings/DiagnosticsActivity.h"
#include "activities/settings/DictionarySelectActivity.h"
#include "activities/settings/FontSelectionActivity.h"
#include "activities/settings/KOReaderSettingsActivity.h"
#include "activities/settings/KeyboardLayoutsActivity.h"
#include "activities/settings/SettingsActivity.h"
#include "activities/settings/StatusBarSettingsActivity.h"
#include "activities/settings/TtfRenderOptionsActivity.h"
#include "components/RedrawTouchQueue.h"
#include "util/LookupHistory.h"

extern ActivityManager activityManager;
extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;

namespace {

using Factory = std::unique_ptr<Activity> (*)();

struct Screen {
  const char* name;  // Activity name, as ActivityManager knows it
  Factory make;
  void (*prepare)(Activity&) = nullptr;  // brings the screen to its FreeInkUI page
};

// The screen keeps a reference to the list, as to the reader's page: it must outlive it.
const std::vector<FootnoteEntry>& footnotes() {
  static std::vector<FootnoteEntry> entries(2);
  std::strcpy(entries[0].number, "1");
  std::strcpy(entries[0].href, "notes.xhtml#n1");
  std::strcpy(entries[1].number, "2");
  std::strcpy(entries[1].href, "notes.xhtml#n2");
  return entries;
}

// Wired but not opened here, checked by test/scripts/test_redraw_touch_queue_wiring.py only:
// WifiSelection (its list needs a finished network scan), SavedItemsHome and EpubClippingList
// (no row to tap without saved items or clippings for an open book).
// Screens whose routing goes through next() (the n° 42 list); n° 10's screens have their own
// smoke steps (--opds-catalog and the slider/option checks).
const Screen kScreens[] = {
    // Settings' OrbitInk root page reads raw taps (no FreeInkUI table, nothing to queue); its
    // list pages are FreeInkUI, as the file browser settings page opened here.
    {"FileBrowserSettings",
     [] {
       return std::unique_ptr<Activity>(
           new SettingsActivity(renderer, mappedInputManager, false, false, SettingsActivity::View::FileBrowser));
     }},
    {"About", [] { return std::unique_ptr<Activity>(new AboutActivity(renderer, mappedInputManager)); }},
    {"Diagnostics", [] { return std::unique_ptr<Activity>(new DiagnosticsActivity(renderer, mappedInputManager)); },
     [](Activity& activity) { static_cast<DiagnosticsActivity&>(activity).simulatorShowDetails(); }},
    {"KOReaderSettings",
     [] { return std::unique_ptr<Activity>(new KOReaderSettingsActivity(renderer, mappedInputManager)); }},
    {"BookOrbitSettings",
     [] { return std::unique_ptr<Activity>(new BookOrbitSettingsActivity(renderer, mappedInputManager)); }},
    {"KeyboardLayouts",
     [] { return std::unique_ptr<Activity>(new KeyboardLayoutsActivity(renderer, mappedInputManager)); }},
    {"StatusBarSettings",
     [] { return std::unique_ptr<Activity>(new StatusBarSettingsActivity(renderer, mappedInputManager)); }},
    {"FontSelect",
     [] { return std::unique_ptr<Activity>(new FontSelectionActivity(renderer, mappedInputManager, nullptr)); }},
    {"TtfRenderOptions",
     [] {
       return std::unique_ptr<Activity>(new TtfRenderOptionsActivity(renderer, mappedInputManager, "Bitter", false));
     }},
    {"DictionarySelect",
     [] { return std::unique_ptr<Activity>(new DictionarySelectActivity(renderer, mappedInputManager)); }},
    {"ControlsOptions",
     [] { return std::unique_ptr<Activity>(new ControlsOptionsActivity(renderer, mappedInputManager)); }},
    {"FileBrowser", [] { return std::unique_ptr<Activity>(new FileBrowserActivity(renderer, mappedInputManager)); }},
    {"NetworkModeSelection",
     [] { return std::unique_ptr<Activity>(new NetworkModeSelectionActivity(renderer, mappedInputManager)); }},
    {"PluginCatalog",
     [] { return std::unique_ptr<Activity>(new PluginCatalogActivity(renderer, mappedInputManager)); }},
    {"EpubReaderFootnotes",
     [] {
       return std::unique_ptr<Activity>(new EpubReaderFootnotesActivity(renderer, mappedInputManager, footnotes()));
     }},
    {"EpubReaderPercentSelection",
     [] {
       return std::unique_ptr<Activity>(new EpubReaderPercentSelectionActivity(renderer, mappedInputManager, 0.5f));
     }},
    {"DictionarySuggestions",
     [] {
       return std::unique_ptr<Activity>(
           new DictionarySuggestionsActivity(renderer, mappedInputManager, {"orbit", "orbital", "orbiter"}));
     }},
    {"LookedUpWords",
     [] {
       // One looked-up word, so the list has a row.
       Storage.mkdir("/redraw-touches");
       LookupHistory::addWord("/redraw-touches", "orbit", LookupHistory::Status::Direct);
       return std::unique_ptr<Activity>(new LookedUpWordsActivity(renderer, mappedInputManager, "/redraw-touches"));
     }},
    {"NearbyBookTransfer",
     [] {
       return std::unique_ptr<Activity>(
           new NearbyBookTransferActivity(renderer, mappedInputManager, NearbyBookTransferActivity::Mode::Receive));
     }},
};

[[noreturn]] void fail(const char* screen, const char* message) {
  LOG_ERR("SMOKE", "Redraw touches, %s: %s", screen, message);
  std::_Exit(2);
}

void render(const char* screen) {
  if (activityManager.requestUpdateAndWait() != RequestUpdateResult::Rendered) fail(screen, "render failed");
}

void tap(Activity& activity, const int x, const int y) {
  mappedInputManager.simulatorInjectTouchDown(x, y);
  activity.loop();
  mappedInputManager.simulatorClearInputFrame();
  mappedInputManager.simulatorInjectTouchRelease(x, y);
  activity.loop();
  mappedInputManager.simulatorClearInputFrame();
}

// A control below the header (the header's back button is handled before routing on
// most screens), searched from the middle of the screen down, then from the top.
bool findControl(int& x, int& y) {
  auto& probe = RedrawTouchQueue::simulatorProbe();
  if (!probe.lookup.find) return false;
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  for (int pass = 0; pass < 2; ++pass) {
    const int from = pass == 0 ? height / 3 : 0;
    const int to = pass == 0 ? height : height / 3;
    for (int py = from; py < to; py += 6) {
      for (int px = 8; px < width; px += 12) {
        if (probe.lookup(static_cast<int16_t>(px), static_cast<int16_t>(py)).action != freeink::ui::NO_ACTION) {
          x = px;
          y = py;
          return true;
        }
      }
    }
  }
  return false;
}

size_t screenIndex = 0;
bool opened = false;

// nullptr when the screen kept and replayed the tap, else what went wrong.
const char* check(const Screen& screen) {
  if (!activityManager.isCurrentActivityNamed(screen.name)) return "screen did not open";
  Activity* activity = activityManager.simulatorCurrentActivity();
  if (screen.prepare) screen.prepare(*activity);
  render(screen.name);
  auto& probe = RedrawTouchQueue::simulatorProbe();
  probe.lookup = RedrawTouchQueue::Lookup{};
  probe.outOfRange = freeink::ui::NO_ACTION;
  // Drawn: the screen's queue must see its routing open once (its first frame) before taps
  // count as aimed at it. A screen may chain a second render after its first.
  for (int pass = 0; pass < 1000; ++pass) {
    activity->loop();
    if (probe.lookup.find && probe.lastScreenReady) break;
    delay(5);
  }
  if (!probe.lastScreenReady) return "routing never opened after the screen was drawn";
  int x = 0;
  int y = 0;
  if (!findControl(x, y)) return "no touch control found, or the screen does not call next()";
  if (probe.outOfRange != freeink::ui::NO_ACTION) return "publishes an action id above RedrawTouchQueue::PROBE_ACTIONS";
  const auto target = probe.lookup(static_cast<int16_t>(x), static_cast<int16_t>(y));
  {
    RenderLock lock;  // keep the render task out while the redraw is simulated
    probe.holdRedraw = true;
    struct Release {
      ~Release() { RedrawTouchQueue::simulatorProbe().holdRedraw = false; }
    } release;
    const uint32_t queued = probe.queued;
    const uint32_t routed = probe.routedLive;
    const uint32_t replayed = probe.replayed;
    tap(*activity, x, y);
    if (probe.routedLive != routed || probe.replayed != replayed) return "a tap was routed during the redraw";
    if (probe.queued != queued + 2) return "the tap made during the redraw was not kept";
    probe.holdRedraw = false;
    // The redraw ends: the press, then the release, one per loop pass.
    activity->loop();
    activity->loop();
    if (probe.replayed != replayed + 2) return "the tap made during the redraw was not replayed";
  }
  LOG_INF("SMOKE", "Redraw touches: %s kept and replayed a tap on action %u value %d", screen.name,
          static_cast<unsigned>(target.action), static_cast<int>(target.value));
  return nullptr;
}

}  // namespace

bool tickRedrawTouchSmokeTest() {
  if (!std::getenv("CROSSINK_SIMULATOR_SMOKE_REDRAW_TOUCHES")) return false;
  constexpr size_t count = sizeof(kScreens) / sizeof(kScreens[0]);
  if (screenIndex == count) {
    LOG_INF("SMOKE", "Simulator smoke test passed: redraw touches kept and replayed on %u screens",
            static_cast<unsigned>(count));
    std::_Exit(0);
  }
  const Screen& screen = kScreens[screenIndex];
  if (!opened) {
    activityManager.replaceActivity(screen.make());
    opened = true;
    return true;
  }
  if (const char* error = check(screen)) {
    if (!std::getenv("REDRAW_TOUCHES_SURVEY")) fail(screen.name, error);
    LOG_ERR("SMOKE", "Redraw touches, %s: SURVEY %s", screen.name, error);
  }
  opened = false;
  ++screenIndex;
  return true;
}
#endif
