#pragma once

#include <FreeInkUIGfxRenderer.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "activities/ScreenTransitionRefresh.h"
#include "components/RedrawTouchQueue.h"
#include "components/UiAppSizes.h"
#include "util/ButtonNavigator.h"
#include "util/ListFocus.h"

struct Rect;
struct ThemeMetrics;
struct WifiCredential;

// Structure to hold WiFi network information
struct WifiNetworkInfo {
  std::string ssid;
  int32_t rssi;
  bool isEncrypted;
  bool hasSavedPassword;             // Whether we have saved credentials for this network
  bool isHiddenPlaceholder = false;  // Synthetic "Add hidden network..." list entry
};

// WiFi selection states
enum class WifiSelectionState {
  AUTO_CONNECTING,    // Trying to connect to the last known network
  SCANNING,           // Scanning for networks
  NETWORK_LIST,       // Displaying available networks
  HIDDEN_SSID_ENTRY,  // Entering SSID for a hidden network
  PASSWORD_ENTRY,     // Entering password for selected network
  CONNECTING,         // Attempting to connect
  CONNECTED,          // Successfully connected
  SAVE_PROMPT,        // Asking user if they want to save the password
  CONNECTION_FAILED,  // Connection failed
  FORGET_PROMPT       // Asking user if they want to forget the network
};

/**
 * WifiSelectionActivity is responsible for scanning WiFi APs and connecting to them.
 * It will:
 * - Enter scanning mode on entry
 * - List available WiFi networks
 * - Allow selection and launch KeyboardEntryActivity for password if needed
 * - Save the password if requested
 * - Call onComplete callback when connected or cancelled
 *
 * The onComplete callback receives true if connected successfully, false if cancelled.
 */
class WifiSelectionActivity final : public Activity {
  ButtonNavigator buttonNavigator;

  WifiSelectionState state = WifiSelectionState::SCANNING;
  size_t selectedNetworkIndex = 0;
  std::vector<WifiNetworkInfo> networks;
  // Number of real (scanned) networks, excluding the synthetic hidden-network entry
  size_t realNetworkCount = 0;

  // Row buffers derived from `networks`, rebuilt after scan data changes and
  // WiFi teardown instead of on every repaint. ListItem labels and values
  // borrow from these activity-owned strings.
  std::vector<std::string> networkStatuses;
  std::vector<freeink::ui::ListItem> networkRowItems;
  ListFocus listFocus;
  void rebuildNetworkRowItems();

  // Selected network for connection
  std::string selectedSSID;
  bool selectedRequiresPassword = false;

  // Connection result
  std::string connectedIP;
  std::string connectionError;

  // Set when entry was refused because the heap is too low to start the WiFi
  // driver safely; the failure screen then exits the activity instead of
  // offering the network list (whose scan would start the driver anyway).
  bool lowMemoryAbort = false;

  // Password to potentially save (from keyboard or saved credentials)
  std::string enteredPassword;

  // Cached MAC address string for display
  std::string cachedMacAddress;

  // Whether network was connected using a saved password (skip save prompt)
  bool usedSavedPassword = false;

  // Whether to attempt auto-connect on entry
  const bool allowAutoConnect;

  // Reader flows keep the reader orientation while WiFi is selected. Button
  // hint text needs the same inverted portrait treatment in that context.
  const bool useReaderButtonHints;

  // Whether we are attempting to auto-connect or auto-scan saved networks.
  bool autoConnecting = false;
  bool tearDownWifiOnExit = false;

  // True when the user stopped auto-connect and asked to see the scan result.
  bool manualNetworkListRequested = false;
  bool emptyScanRetried = false;  // one automatic rescan per visit after an empty scan

  // Saved SSIDs already attempted during the current auto-connect session.
  std::vector<std::string> autoAttemptedSsids;

  // Save/forget prompt selection (0 = Yes, 1 = No)
  int savePromptSelection = 0;
  int forgetPromptSelection = 0;

  // Connection timeout
  static constexpr unsigned long CONNECTION_TIMEOUT_MS = 15000;
  static constexpr unsigned long CONNECTION_STATUS_LOG_INTERVAL_MS = 2000;
  static constexpr unsigned long AUTO_CONNECTION_TIMEOUT_MS = 7000;
  unsigned long connectionStartTime = 0;
  unsigned long lastConnectionStatusLogTime = 0;
  int lastLoggedWifiStatus = -1;

  // The radio can refuse a scan right after a join that failed: ask again this many
  // times before showing the list without it. A scan that ran and failed is not repeated.
  static constexpr uint8_t SCAN_RETRIES = 3;
  static constexpr unsigned long SCAN_RETRY_DELAY_MS = 500;
  static constexpr unsigned long SCAN_REFUSED_WITHIN_MS = 5000;
  uint8_t scanRetriesLeft = 0;
  unsigned long scanRequestedAt = 0;

  // FreeInkApp hosts the network list (themed rows, touch routing); every
  // other state keeps its legacy centered-text rendering.
  using UiApp = ScreenUiApp;
  freeink::ui::GfxRendererTarget uiTarget;  // must precede `app`: the app holds a reference to it
  UiApp app;
  // render() rebuilds the app's interaction table; loop() only routes touch
  // snapshots against it while this is true (the two run on different tasks).
  std::atomic<bool> uiReady{false};
  RedrawTouchQueue redrawTouches;  // taps during a redraw (main loop only)
  int visibleRows = 1;             // rows per page at the current scale; set by the screen builder
  int topIndex = 0;                // viewport scroll position, decoupled from the selection
  ScreenTransitionRefresh screenTransitionRefresh;

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);

  void renderNetworkList(const Rect* screen, const ThemeMetrics* metrics);
  void renderConnecting(const Rect* screen, const ThemeMetrics* metrics) const;
  void renderConnected(const Rect* screen, const ThemeMetrics* metrics) const;
  void renderSavePrompt(const Rect* screen, const ThemeMetrics* metrics) const;
  void renderConnectionFailed(const Rect* screen, const ThemeMetrics* metrics) const;
  void renderForgetPrompt(const Rect* screen, const ThemeMetrics* metrics) const;

  void startWifiScan(bool autoScan = false);
  void requestScan();
  void releaseWifiForNetworkList();
  void showWifiScanFailure();
  void processWifiScanResults();
  void setNetworks(std::vector<WifiNetworkInfo> found);
  static void appendHiddenNetworkEntry(std::vector<WifiNetworkInfo>& list);
  void selectNetwork(int index);
  void promptHiddenSsid();
  void promptPasswordEntry();
  void attemptConnection();
  void forgetSelectedNetwork();
  void checkConnectionStatus();
  bool tryAutoConnectCredential(const WifiCredential& cred);
  bool tryNextSavedNetworkFromScan();
  void handleAutoConnectFailure();
  void showNetworkListFromAutoConnect();
  bool hasAttemptedAutoSsid(const std::string& ssid) const;
  std::string getSignalStrengthIndicator(int32_t rssi) const;
  static const char* networkSecuritySummary(const WifiNetworkInfo& network);

  void saveEnteredNetwork();
  void onComplete(bool connected);

 public:
  explicit WifiSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool autoConnect = true,
                                 bool useReaderButtonHints = false);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return true; }
#ifdef SIMULATOR
  bool simulatorShowsNetworkList() const { return state == WifiSelectionState::NETWORK_LIST && !networks.empty(); }
  bool simulatorFocusShown() const { return listFocus.isShown(); }
  int simulatorSelectedIndex() const { return static_cast<int>(selectedNetworkIndex); }
  // The subtitle drawn under the row for ssid, or nullptr when no such row exists.
  const char* simulatorRowSubtitle(const char* ssid) const {
    for (size_t i = 0; i < networks.size() && i < networkRowItems.size(); ++i) {
      if (networks[i].ssid == ssid) return networkRowItems[i].subtitle;
    }
    return nullptr;
  }
#endif
};
