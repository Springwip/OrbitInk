#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <cassert>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "MenuRefreshCadence.h"
#include "util/QuickLockTrigger.h"
#include "util/ScreenshotInfo.h"

#ifndef portMUX_INITIALIZER_UNLOCKED
struct portMUX_TYPE {};
#define portMUX_INITIALIZER_UNLOCKED \
  {                                  \
  }
#endif

enum class StrId : uint16_t;

class Activity;  // forward declaration
struct BookOrbitCatalogLink;
class RenderLock;  // forward declaration

struct LiveLightSwipeState {
  Activity* owner = nullptr;
  bool tracking = false;
  bool active = false;
  bool blocked = false;
  bool changed = false;
  bool initialOn = false;
  uint8_t action = 0;
  int startX = 0;
  int startY = 0;
  int firstX = 0;
  int firstY = 0;
  int secondX = 0;
  int secondY = 0;
  int direction = 0;
  int movementSign = 0;
  bool vertical = false;
  uint8_t initialValue = 0;
};

enum class RequestUpdateResult { Rendered, Rejected };
enum class HomeMenuItem { NONE, FILE_BROWSER, LIBRARY, BOOKORBIT_BROWSER, FILE_TRANSFER, SETTINGS_MENU };

/**
 * ActivityManager
 *
 * This mirrors the same concept of Activity in Android, where an activity represents a single screen of the UI. The
 * manager is responsible for launching activities, and ensuring that only one activity is active at a time.
 *
 * It also provides a stack mechanism to allow activities to launch sub-activities and get back the results when the
 * sub-activity is done. For example, the WebServer activity can launch a WifiSelect activity to let the user choose a
 * wifi network, and get back the selected network when the user is done.
 *
 * Main differences from Android's ActivityManager:
 * - No onPause/onResume, since we don't have a concept of background activities
 * - onActivityResult is implemented via a callback instead of a separate method, for simplicity
 */
class ActivityManager {
  friend class RenderLock;
  friend class FrameHold;

 protected:
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  std::vector<std::unique_ptr<Activity>> stackActivities;
  std::unique_ptr<Activity> currentActivity;
  LiveLightSwipeState edgeLightSwipe;
  LiveLightSwipeState twoFingerLightSwipe;

  void exitActivity(const RenderLock& lock);
  // Guarded by RenderLock. See MenuRefreshCadence.
  MenuRefreshCadence menuRefresh;
  static HalDisplay::RefreshMode menuRefreshPolicy(void* ctx, HalDisplay::RefreshMode asked, bool progress);
  // Apply navigation and render requests without polling the outgoing activity.
  void processPendingActivities();

  // Pending activity to be launched on next loop iteration
  std::unique_ptr<Activity> pendingActivity;
  enum class PendingAction { None, Push, Pop, Replace };
  PendingAction pendingAction = PendingAction::None;
  // Set once What's New has entered this boot, so a dismissal whose save failed doesn't re-show it.
  bool releaseNotesShown = false;
  // Target reader retained underneath nested screens while Home/Reader cancels
  // each child through the ordinary activity-result path.
  Activity* pendingHomeReaderTarget = nullptr;

  // A one-shot Home selection to restore after Settings replaces Home. This
  // is intentionally not persisted as recent-book order.
  std::string preferredHomeBookPath;
  bool returningHomeThroughSettings = false;

  // Task to render and display the activity
  TaskHandle_t renderTaskHandle = nullptr;
  // Guarded by RenderLock. Entry may explicitly render a ready loading screen
  // with requestUpdateAndWait(), but stale/asynchronous notifications must wait.
  bool enteringActivity = false;
  bool entryRenderRequested = false;
  // No frame starts while a screen rewrites what it draws (FrameHold, result handlers),
  // unless requestUpdate(true) or requestUpdateAndWait() says that it is ready.
  std::atomic<bool> framesHeld{false};
  // Guarded by RenderLock. The next render only has to supply the pixels behind
  // a partial-screen overlay, so the activity may skip its panel refresh.
  bool backdropRenderRequested = false;
#if ORBITINK_PERF_TRACE
  // Field timing for perf comparisons (eego_a4-debug): onEnter cost and the time
  // from entering an activity until its first render() returns.
  unsigned long perfEnterStartedMs = 0;
  unsigned long perfEnterMs = 0;
  bool perfFirstFramePending = false;
#endif
  bool touchHardwareAvailable = false;
  void enterCurrentActivity();
  static void renderTaskTrampoline(void* param);
  [[noreturn]] virtual void renderTaskLoop();

  // Set by requestUpdateAndWait(), taken by the render task when it starts a frame: both under renderingMutex.
  // Note: only one waiting task is supported at a time
  TaskHandle_t waitingTaskHandle = nullptr;

  // Mutex to protect rendering operations from race conditions
  // Must only be used via RenderLock
  SemaphoreHandle_t renderingMutex = nullptr;

  // Whether to trigger a render after the current loop()
  // This variable must only be set by the main loop, to avoid race conditions
  std::atomic<bool> requestedUpdate{false};
  // A popped full-screen child leaves its pixels in the framebuffer until the
  // restored activity renders. Partial-screen overlays must not preserve that
  // stale child as their backdrop.
  std::atomic<bool> restoredActivityNeedsRender{false};

  Activity* findEpubReader() const;
  bool handleHomeReaderShortcut();
  bool continueHomeReaderUnwind();
  bool handleGlobalHomeGesture();

 public:
  explicit ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : renderer(renderer), mappedInput(mappedInput), renderingMutex(xSemaphoreCreateMutex()) {
    assert(renderingMutex != nullptr && "Failed to create rendering mutex");
    stackActivities.reserve(10);
  }
  ~ActivityManager() { assert(false); /* should never be called */ };

  void begin(uint32_t renderTaskStackBytes = 16384);
  void loop();

  // Will replace currentActivity and drop all activities on stack
  void replaceActivity(std::unique_ptr<Activity>&& newActivity);

  // goTo... functions are convenient wrapper for replaceActivity()
  void goToFileTransfer(std::string returnBookPath = {});
  void goToCalibreWireless(const std::string& returnBookPath = {});
  void goToJoinNetworkFileTransfer(const std::string& returnBookPath = {});
  void goToHotspotFileTransfer(const std::string& returnBookPath = {});
  void goToUsbDrive();
  bool resumeFileTransferFromNetworkBoot(uint32_t payload);
  void goToSettings(bool dismissOnUpSwipe = false);
  void markReleaseNotesShown() { releaseNotesShown = true; }
  void goToFileBrowser(std::string path = {});
  void goToLibrary();
  // The Library opened on one series' screen (a book detail's series link); the series tab
  // when the series is not on the current one.
  void goToLibrarySeries(std::string series);
  // The navigation bar's Library tab: the Library, or the file browser when Swap
  // Library/Files is on.
  void goToLibraryTab();
  void goToBrowser();
  bool goToOpdsServer(uint32_t serverIndex, bool networkBootReady = false);
  // The BookOrbit tab: the hub page (account, books to download, progress, catalog). Without the
  // OrbitInk chrome the tab is the catalog itself.
  void goToBookOrbitHub();
  // networkBootReady: called from the catalog's own minimal network boot, which leaving it
  // must restart out of. False only when the browser could not be allocated.
  bool goToBookOrbitCatalog(bool networkBootReady = false);
  // Enters the catalog at one book, which it downloads, or at a drill-down section.
  bool goToBookOrbitCatalog(BookOrbitCatalogLink link);
  // The BookOrbit Home's own sync, in place or through its network boot (NetworkInPlace).
  // networkBootReady: called from that boot.
  bool goToBookOrbitHomeRefresh(bool networkBootReady = false);
  void goToBookOrbitAuth();
  void goToReader(std::string path, bool suppressBackRelease = false, bool allowFastInitialRefresh = false,
                  bool cleanImageBaseOnEntry = false, bool keepWakeFrame = false);
  // A book opened by the person from a list: goToReader(), after a BookOrbit check when
  // "Sync When Opening a Book" is on (BookOrbitOpenCheck).
  void openBook(std::string path);
  // recordForRedraw: the BookOrbit sleep sync follows and draws the sleep screen again
  // (see SleepScreenPass). Returns true only when sleep rendered a known complete B/W frame.
  bool goToSleep(bool fromTimeout = false, bool recordForRedraw = false);
  void goToBoot();
  void goToFullScreenMessage(StrId title, StrId message);
  void goToCrashReport();
  void goHome(HomeMenuItem initialMenuItem = HomeMenuItem::NONE,
              HalDisplay::RefreshMode initialRefreshMode = HalDisplay::FAST_REFRESH);

  // Home with this book's sheet open over it.
  void goToBookSheet(std::string path);

  // This will move current activity to stack instead of deleting it
  void pushActivity(std::unique_ptr<Activity>&& activity);

  // Remove the currentActivity, returning the last one on stack
  // Note: if popActivity() on last activity on the stack, we will goHome()
  void popActivity();

  bool preventAutoSleep() const;
  bool requiresExclusiveStorageLoop() const;
  // A push, pop or replace is waiting for the next loop(): another push now would drop it.
  bool hasPendingChange() const { return pendingAction != PendingAction::None; }
  // The active activity has an open modal that owns all global shortcuts and
  // gestures until it is dismissed.
  bool blocksGlobalInput() const;
  bool isHomeActivity() const;
  bool isReaderActivity() const;
  bool openReaderSettingsForTouchscreenEscapeHatch();
  bool handleHomeButtonBackOrHome();
  bool openReaderMenuFromShortcut();
  bool handleShortcutAction(uint8_t action);
#ifdef SIMULATOR
  bool isCurrentActivityNamed(const char* activityName) const;
  Activity* simulatorCurrentActivity() const { return currentActivity.get(); }
#endif
  bool isCurrentActivity(const Activity* activity) const { return currentActivity.get() == activity; }
  bool canSnapshotForSleepOverlay() const;
  bool requestManualReaderRefresh();
  // The frontlight panel over that activity, as the top-edge swipe opens it. False when
  // the board has no light (and no reader details to show) or memory is short.
  bool openFrontlightPanelOver(Activity& activity);
  bool handleShortcutAction(CrossPointSettings::SHORT_PWRBTN action);
  bool handleQuickLockUnlock(QuickLockTrigger trigger);
  void persistGlobalSettings();
  bool beginGlobalSettingsEdit();
  void endGlobalSettingsEdit();
  void notifyInputLockChanged(bool locked);
  void notifyUserInput();
  bool skipLoopDelay() const;
  uint8_t inputPollDelayMs() const;
  std::string getCurrentBookPath() const;
  ScreenshotInfo getScreenshotInfo() const;

  // If immediate is true, the update will be triggered immediately.
  // Otherwise, it will be deferred until the end of the current loop iteration.
  void requestUpdate(bool immediate = false);

  // Main-loop only, without RenderLock: restore the reader pixels covered by
  // a dismissed popup inside a partial-screen overlay.
  bool restoreBackdropBehindCurrentOverlay();

  // Trigger a render and block until it completes.
  // Returns Rejected when a synchronous render would be unsafe, such as from the render task,
  // while another task is already waiting, or while holding a RenderLock.
  RequestUpdateResult requestUpdateAndWait();

 private:
  RequestUpdateResult requestUpdateAndWait(bool backdropOnly);
  // Main-loop only, without RenderLock: render the current activity as the
  // backdrop of an overlay that repaints the panel itself.
  RequestUpdateResult requestBackdropRenderAndWait();
};

extern ActivityManager activityManager;  // singleton, to be defined in main.cpp
