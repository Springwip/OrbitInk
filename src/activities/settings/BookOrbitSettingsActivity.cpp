#include "BookOrbitSettingsActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "BookOrbitCredentialStore.h"
#include "BookOrbitHomeStore.h"
#include "InputFocus.h"
#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/ActivityManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/settings/BookOrbitAuthActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "network/SavedWifiConnect.h"

namespace fui = freeink::ui;

namespace {
constexpr int MENU_ITEMS = 10;
// The folder row reuses the OPDS strings: "Download Folder" and "SD Root" are
// generic and already translated in every language file.
const StrId menuNames[MENU_ITEMS] = {StrId::STR_USERNAME,
                                     StrId::STR_PASSWORD,
                                     StrId::STR_BOOKORBIT_SERVER_URL,
                                     StrId::STR_AUTHENTICATE,
                                     StrId::STR_BOOKORBIT_CATALOG,
                                     StrId::STR_OPDS_DOWNLOAD_FOLDER,
                                     StrId::STR_SYNC_BEHAVIOR,
                                     StrId::STR_BOOKORBIT_SYNC_ON_SLEEP,
                                     StrId::STR_BOOKORBIT_CHECK_ON_OPEN,
                                     StrId::STR_BOOKORBIT_HOME_LISTS};
constexpr int HOME_ROW = 9;
constexpr int SYNC_ON_SLEEP_ROW = 7;
constexpr int CHECK_ON_OPEN_ROW = 8;
// The Home page: the refresh of the lists Customize picks shelves from.
constexpr int HOME_ITEMS = 1;
constexpr int REFRESH_ROW = 0;
const StrId homeNames[HOME_ITEMS] = {StrId::STR_HOME_REFRESH_LISTS};
constexpr unsigned long FAILURE_MESSAGE_MS = 2500;
constexpr fui::ActionId ACTION_ROW = 1;

// Mirrors OpdsServerListActivity's normalizeDownloadFolder: "" for the SD root,
// otherwise a leading and no trailing slash, so folder + "/file.epub" is a path.
std::string normalizeDownloadFolder(std::string folder) {
  while (!folder.empty() && (folder.front() == ' ' || folder.front() == '\t')) folder.erase(folder.begin());
  while (!folder.empty() && (folder.back() == ' ' || folder.back() == '\t')) folder.pop_back();
  if (folder.empty() || folder == "/") return "";
  if (folder.front() != '/') folder.insert(folder.begin(), '/');
  while (folder.size() > 1 && folder.back() == '/') folder.pop_back();
  return folder;
}
}  // namespace

BookOrbitSettingsActivity::BookOrbitSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                     const Page page, const bool networkBoot)
    : Activity("BookOrbitSettings", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()),
      page(page),
      networkBoot(networkBoot) {}

int BookOrbitSettingsActivity::rowCount() const { return page == Page::Home ? HOME_ITEMS : MENU_ITEMS; }

void BookOrbitSettingsActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<BookOrbitSettingsActivity*>(user);
  if (event.value < 0 || event.value >= self->rowCount()) return;
  {
    // listNav and the viewport are render-owned; the render task may be mid-pass on S3.
    RenderLock lock(*self);
    self->selectedIndex = static_cast<size_t>(event.value);
    self->listNav.selected = event.value;
    self->topIndex = self->listNav.top;
    self->focusShown = true;
  }
  // Activation opens a keyboard/sub-activity or repaints a new value; a
  // lingering flash would gray an unrelated row.
  self->app.clearTapFlash();
  self->handleSelection();
}

void BookOrbitSettingsActivity::onEnter() {
  Activity::onEnter();
  redrawTouches.reset();

  selectedIndex = networkBoot ? REFRESH_ROW : 0;
  // Opened by a tap, the page starts with no highlighted row (0.1.0-beta.2 control C5);
  // the first button press shows the focus on the first row. Opened with a button (Power,
  // or the Menu steered with the buttons), the focus is already in use and stays shown.
  focusShown = networkBoot || InputFocus::focusVisible(mappedInput.hasTouchHardware());
  uiReady = false;
  visibleRows = 1;
  topIndex = 0;
  listNav.reset(static_cast<int>(selectedIndex));
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &BookOrbitSettingsActivity::onRowEvent, this);
  app.setScreen(&BookOrbitSettingsActivity::listScreen, this);
  // The network boot counts the lists once its refresh is over: its TLS session comes first.
  if (page == Page::Home && !networkBoot) {
    hasShelfOptions = BookOrbitHomeStore::countShelfOptions(optionCollections, optionScopes);
  }
  if (networkBoot) {
    fetching = true;
    startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                           [this](const ActivityResult& result) {
                             // Out of this callback: the session belongs on loop()'s stack.
                             // Without Wi-Fi, loop() only reads the list already saved.
                             fetchOnline = !result.isCancelled;
                             fetchPending = true;
                           });
  }
  requestUpdate();
}

void BookOrbitSettingsActivity::onExit() { Activity::onExit(); }

void BookOrbitSettingsActivity::loop() {
  if (fetchPending) {
    fetchPending = false;
    fetchShelfOptions();
    return;
  }
  if (fetching) return;
  if (fetchFailed) {
    if (millis() - failedAt < FAILURE_MESSAGE_MS) return;
    fetchFailed = false;
    requestUpdate();
  }
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    if (page == Page::Home) {
      leaveHome();
    } else {
      finishAfterBackPress();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!focusShown) {
      focusShown = true;
      requestUpdate();
      return;
    }
    handleSelection();
    return;
  }

  // Touch goes through the FreeInkApp: render() registered the row hit rects;
  // route the snapshot and let onRowEvent dispatch.
  fui::InputSnapshot snap{};
  if (redrawTouches.next(uiReady, touchSnapshotFrom(mappedInput), snap, RedrawTouchQueue::anyTarget(app))) {
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;  // dispatched to onRowEvent
    }
  }

  const int count = rowCount();
  // A vertical swipe pages the list, as in KOReader Sync; the focus stays where it was.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    {
      RenderLock lock(*this);
      listNav.top = topIndex;
      const int pageRows = listNav.pageRowsFor(count);
      listNav.scrollBy(swipe == MappedInputManager::SwipeDir::Up ? pageRows : -pageRows, count);
      topIndex = listNav.top;
    }
    requestUpdate();
    return;
  }
  buttonNavigator.onNext([this, count] {
    if (!focusShown) {
      focusShown = true;
      requestUpdate();
      return;
    }
    {
      RenderLock lock(*this);
      selectedIndex = (selectedIndex + 1) % count;
      listNav.selected = static_cast<int>(selectedIndex);
      listNav.top = topIndex;
      listNav.follow(count);
      topIndex = listNav.top;
    }
    requestUpdate();
  });

  buttonNavigator.onPrevious([this, count] {
    if (!focusShown) {
      focusShown = true;
      requestUpdate();
      return;
    }
    {
      RenderLock lock(*this);
      selectedIndex = (selectedIndex + count - 1) % count;
      listNav.selected = static_cast<int>(selectedIndex);
      listNav.top = topIndex;
      listNav.follow(count);
      topIndex = listNav.top;
    }
    requestUpdate();
  });
}

void BookOrbitSettingsActivity::handleSelection() {
  if (page == Page::Home) {
    handleHomeSelection();
  } else if (selectedIndex == 0) {
    // Username
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_BOOKORBIT_USERNAME),
                                                                   BOOKORBIT_STORE.getUsername(), 64, InputType::Text),
                           [this](const ActivityResult& result) {
                             if (!result.isCancelled) {
                               const auto& kb = std::get<KeyboardResult>(result.data);
                               BOOKORBIT_STORE.setCredentials(kb.text, BOOKORBIT_STORE.getPassword());
                               BOOKORBIT_STORE.saveToFile();
                             }
                           });
  } else if (selectedIndex == 1) {
    // Password
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_BOOKORBIT_PASSWORD),
                                                                   BOOKORBIT_STORE.getPassword(), 64, InputType::Text),
                           [this](const ActivityResult& result) {
                             if (!result.isCancelled) {
                               const auto& kb = std::get<KeyboardResult>(result.data);
                               BOOKORBIT_STORE.setCredentials(BOOKORBIT_STORE.getUsername(), kb.text);
                               BOOKORBIT_STORE.saveToFile();
                             }
                           });
  } else if (selectedIndex == 2) {
    // Server URL - prefill with https:// if empty to save typing
    const std::string currentUrl = BOOKORBIT_STORE.getServerUrl();
    const std::string prefillUrl = currentUrl.empty() ? "https://" : currentUrl;
    startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_BOOKORBIT_SERVER_URL),
                                                                   prefillUrl, 128, InputType::Url),
                           [this](const ActivityResult& result) {
                             if (!result.isCancelled) {
                               const auto& kb = std::get<KeyboardResult>(result.data);
                               const std::string urlToSave =
                                   (kb.text == "https://" || kb.text == "http://") ? "" : kb.text;
                               BOOKORBIT_STORE.setServerUrl(urlToSave);
                               BOOKORBIT_STORE.saveToFile();
                             }
                           });
  } else if (selectedIndex == 3) {
    // Authenticate
    if (!BOOKORBIT_STORE.hasCredentials()) {
      // Can't authenticate without credentials - just show message briefly
      return;
    }
    // Replaces this screen rather than stacking on top of it, so the TLS handshake gets
    // the memory the settings stack was holding (see ActivityManager::goToBookOrbitAuth).
    activityManager.goToBookOrbitAuth();
  } else if (selectedIndex == 4) {
    // Browse Catalog
    if (!BOOKORBIT_STORE.hasCredentials()) {
      return;
    }
    activityManager.goToBookOrbitCatalog();
  } else if (selectedIndex == 5) {
    // Catalog download folder ("" = SD root); created on first download.
    startActivityForResult(
        std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_OPDS_DOWNLOAD_FOLDER),
                                                BOOKORBIT_STORE.getDownloadFolder(), 64, InputType::Text),
        [this](const ActivityResult& result) {
          if (!result.isCancelled) {
            const auto& kb = std::get<KeyboardResult>(result.data);
            BOOKORBIT_STORE.setDownloadFolder(normalizeDownloadFolder(kb.text));
            BOOKORBIT_STORE.saveToFile();
          }
        });
  } else if (selectedIndex == 6) {
    const auto current = BOOKORBIT_STORE.getSyncBehavior();
    BOOKORBIT_STORE.setSyncBehavior(current == BookOrbitSyncBehavior::ASK_EVERY_TIME
                                        ? BookOrbitSyncBehavior::SMART
                                        : BookOrbitSyncBehavior::ASK_EVERY_TIME);
    BOOKORBIT_STORE.saveToFile();
    requestUpdate();
  } else if (selectedIndex == 7) {
    BOOKORBIT_STORE.setSyncOnSleep(!BOOKORBIT_STORE.getSyncOnSleep());
    BOOKORBIT_STORE.saveToFile();
    requestUpdate();
  } else if (selectedIndex == CHECK_ON_OPEN_ROW) {
    BOOKORBIT_STORE.setCheckOnOpen(!BOOKORBIT_STORE.getCheckOnOpen());
    BOOKORBIT_STORE.saveToFile();
    requestUpdate();
  } else if (selectedIndex == HOME_ROW) {
    startActivityForResult(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInput, Page::Home),
                           [](const ActivityResult&) {});
  }
}

void BookOrbitSettingsActivity::handleHomeSelection() {
  // Without an account there is no server to ask.
  if (BOOKORBIT_STORE.hasCredentials()) silentRestartToNetwork(NetworkBootTarget::BOOKORBIT_HOME_SHELVES);
}

void BookOrbitSettingsActivity::fetchShelfOptions() {
  bool fetched = false;
  if (fetchOnline) {
    sdFontSystem.releaseForNetwork(renderer);
    if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
      LOG_ERR("BookOrbit", "Shelf options refresh could not be shown");
    }
    fetched = BookOrbitHomeStore::refreshShelfOptions();
    SavedWifiConnect::disconnect();
  }
  {
    RenderLock lock(*this);
    hasShelfOptions = BookOrbitHomeStore::countShelfOptions(optionCollections, optionScopes);
    fetching = false;
    fetchFailed = fetchOnline && !fetched;
  }
  failedAt = millis();
  requestUpdate();
}

void BookOrbitSettingsActivity::leaveHome() {
  // Wi-Fi has been up in this boot: only a restart gives its heap back whole.
  if (networkBoot) {
    silentRestart();
    return;
  }
  finishAfterBackPress();
}

void BookOrbitSettingsActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<BookOrbitSettingsActivity*>(user)->buildListScreen(screen);
}

void BookOrbitSettingsActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Content below the GUI.drawHeader band, above the button hints.
  screen.setContentMargin(
      fui::Insets{static_cast<int16_t>(metrics.topPadding + TouchHeaderBackButton::height(metrics, mappedInput)), 0,
                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  // Per-render owned value strings; items point into them for the draw only.
  const int count = rowCount();
  std::vector<std::string> values(count);
  const bool hasCredentials = BOOKORBIT_STORE.hasCredentials();
  for (int i = 0; i < count; i++) {
    if (page == Page::Home) {
      if (hasShelfOptions) {
        char counts[48];
        snprintf(counts, sizeof(counts), tr(STR_HOME_SHELF_OPTIONS_FORMAT), optionCollections, optionScopes);
        values[i] = counts;
      }
    } else if (i == 0) {
      const auto username = BOOKORBIT_STORE.getUsername();
      values[i] = username.empty() ? tr(STR_NOT_SET) : username;
    } else if (i == 1) {
      values[i] = BOOKORBIT_STORE.getPassword().empty() ? tr(STR_NOT_SET) : "******";
    } else if (i == 2) {
      const auto serverUrl = BOOKORBIT_STORE.getServerUrl();
      values[i] = serverUrl.empty() ? tr(STR_NOT_SET) : serverUrl;
    } else if (i == 5) {
      const std::string& folder = BOOKORBIT_STORE.getDownloadFolder();
      values[i] = folder.empty() ? tr(STR_OPDS_SD_ROOT) : folder;
    } else if (i == 6) {
      values[i] = BOOKORBIT_STORE.getSyncBehavior() == BookOrbitSyncBehavior::SMART ? tr(STR_SMART_SYNC)
                                                                                    : tr(STR_ASK_EVERY_TIME);
    } else if (i == SYNC_ON_SLEEP_ROW || i == CHECK_ON_OPEN_ROW) {
      // Drawn as a switch (below).
    } else if (i == HOME_ROW) {
      values[i] = ">";  // a page of its own: a chevron under the OrbitInk theme
    } else {
      // Authenticate and Browse Catalog both need credentials to do anything; with them,
      // each opens a screen.
      values[i] = hasCredentials ? ">" : tr(STR_SET_CREDENTIALS_FIRST);
    }
  }

  std::vector<fui::ListItem> items;
  items.reserve(count);
  for (int i = 0; i < count; i++) {
    fui::ListItem item;
    item.label = I18N.get(page == Page::Home ? homeNames[i] : menuNames[i]);
    if (!values[i].empty()) item.value = values[i].c_str();
    uiNavigationCaret(item);
    // Without the OrbitInk chevron, a bare ">" would read as a value.
    if (item.value && item.value[0] == '>' && item.value[1] == '\0') item.value = nullptr;
    if (page != Page::Home && i == SYNC_ON_SLEEP_ROW) {
      item.toggle = true;
      item.toggleChecked = BOOKORBIT_STORE.getSyncOnSleep();
    }
    if (page != Page::Home && i == CHECK_ON_OPEN_ROW) {
      item.toggle = true;
      item.toggleChecked = BOOKORBIT_STORE.getCheckOnOpen();
    }
    item.actionValue = static_cast<int16_t>(i);
    items.push_back(item);
  }

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.selectedIndex = focusShown ? static_cast<int16_t>(selectedIndex) : static_cast<int16_t>(-1);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;               // air between the value and the row edge
  // Full labels on two lines rather than "Server U…" beside a long URL (0.1.0-beta.1 report).
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = 2;
  const auto rows = configureUiList(props, screen.theme(), screen.body());
  visibleRows = rows > 0 ? rows : 1;
  // Two-line labels make rows variable height; ListNav pages by what was drawn.
  listNav.selected = static_cast<int>(selectedIndex);
  listNav.top = topIndex;
  listNav.syncToProps(screen.body(), props.rowHeight, props.rowGap, count, props);
  topIndex = listNav.top;
  // After syncToProps, which writes the selection: opened by a tap, no row is highlighted.
  if (!focusShown) props.selectedIndex = -1;
  screen.list(props);
}

void BookOrbitSettingsActivity::render(RenderLock&&) {
  renderer.clearScreen();

  // Header via GUI.drawHeader (already FreeInkUI-themed) for the battery
  // indicator; the rest of the screen renders through the app.
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  const char* title = page == Page::Home ? tr(STR_BOOKORBIT_HOME_LISTS) : tr(STR_BOOKORBIT_SYNC);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, title, false);
  } else {
    GUI.drawHeader(renderer, header, title);
  }

  uiReady = false;
  app.render();
  uiReady = true;
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  if (fetching || fetchFailed) {
    GUI.drawPopup(renderer, fetching ? tr(STR_LOADING) : tr(STR_BOOKORBIT_CATALOG_ERROR));
  }

  renderer.displayBuffer();
}
