#include "NetworkModeSelectionActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <iterator>

#include "AppCapabilities.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "components/icons/syncIcons.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_ROW = 1;

struct MenuEntry {
  NetworkMode mode;
  StrId label;
  StrId description;
  UIIcon icon;
};

// Display order.
constexpr MenuEntry MENU_ENTRIES[] = {
    {NetworkMode::OPDS_BROWSER, StrId::STR_OPDS_BROWSER, StrId::STR_OPDS_SERVERS, UIIcon::Opds},
    {NetworkMode::JOIN_NETWORK, StrId::STR_JOIN_NETWORK, StrId::STR_JOIN_DESC, UIIcon::Wifi},
    {NetworkMode::CONNECT_CALIBRE, StrId::STR_CALIBRE_WIRELESS, StrId::STR_CALIBRE_DESC, UIIcon::Library},
    {NetworkMode::CREATE_HOTSPOT, StrId::STR_CREATE_HOTSPOT, StrId::STR_HOTSPOT_DESC, UIIcon::Hotspot},
#if ORBITINK_APP_CAP_USB_DRIVE
    {NetworkMode::USB_DRIVE, StrId::STR_USB_DRIVE, StrId::STR_USB_DRIVE_DESC, UIIcon::Transfer},
#endif
};
constexpr int MENU_ENTRY_COUNT = static_cast<int>(std::size(MENU_ENTRIES));

const freeink::Icon& menuIcon(const NetworkMode mode) {
  switch (mode) {
    case NetworkMode::OPDS_BROWSER:
      return ORBITINK_ICON(library);
    case NetworkMode::JOIN_NETWORK:
      return ORBITINK_ICON(wifi);
    case NetworkMode::CONNECT_CALIBRE:
      return ORBITINK_ICON(download);
    case NetworkMode::CREATE_HOTSPOT:
      return ORBITINK_ICON(web);
    default:
      return ORBITINK_ICON(transfer);
  }
}
}  // namespace

NetworkModeSelectionActivity::NetworkModeSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("NetworkModeSelection", renderer, mappedInput), ui(renderer) {}

void NetworkModeSelectionActivity::selectCurrent() {
  if (selectedIndex >= 0 && selectedIndex < MENU_ENTRY_COUNT) onModeSelected(MENU_ENTRIES[selectedIndex].mode);
}

void NetworkModeSelectionActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<NetworkModeSelectionActivity*>(user);
  if (event.value < 0 || event.value >= MENU_ENTRY_COUNT) return;
  self->selectedIndex = event.value;
  // Selection leaves this screen; a lingering flash would gray an unrelated
  // element on the next render.
  self->ui.app.clearTapFlash();
  self->selectCurrent();
}

void NetworkModeSelectionActivity::onEnter() {
  Activity::onEnter();

  selectedIndex = 0;
  buttonSelectionActive = !mappedInput.hasTouchHardware();
  ui.closeRouting();
  visibleRows = 1;
  topIndex = 0;
  listNav.reset(buttonSelectionActive ? selectedIndex : -1);
  ui.reset();
  ui.app.on(ACTION_ROW, &NetworkModeSelectionActivity::onRowEvent, this);
  ui.app.setScreen(&NetworkModeSelectionActivity::listScreen, this);
  requestUpdate();
}

void NetworkModeSelectionActivity::onExit() { Activity::onExit(); }

void NetworkModeSelectionActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    onCancel();
    return;
  }
  // Handle back button - cancel
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    onCancel();
    return;
  }

  // Handle confirm button - select current option
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    mappedInput.suppressNextConfirmRelease();
    selectCurrent();
    return;
  }

  // Touch goes through the FreeInkApp: render() registered the row hit rects;
  // route the snapshot and let onRowEvent dispatch.
  {
    fui::ActionEvent event{};
    if (ui.routeTouch(mappedInput, event)) {
      if (ui.app.invalidated()) requestUpdate();
      if (event) return;  // dispatched to onRowEvent
    }
  }

  // Swipes scroll the viewport; the selection stays put and button
  // navigation pulls the view back to it.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    bool moved = false;
    {
      RenderLock lock(*this);
      listNav.selected = buttonSelectionActive ? selectedIndex : -1;
      listNav.top = topIndex;
      listNav.visibleRows = visibleRows;
      // Page by the rows the last layout measured, not the fixed-height
      // estimate: wrapped subtitles fit fewer rows, and paging by the larger
      // estimate would skip the ones in between.
      const int page = listNav.pageRowsFor(MENU_ENTRY_COUNT);
      moved = listNav.scrollBy(swipe == MappedInputManager::SwipeDir::Up ? page : -page, MENU_ENTRY_COUNT);
      topIndex = listNav.top;
    }
    if (moved) {
      requestUpdate();
    }
    return;
  }

  // Handle navigation
  buttonNavigator.onNext([this] {
    {
      RenderLock lock(*this);
      selectedIndex = ButtonNavigator::nextIndex(selectedIndex, MENU_ENTRY_COUNT);
      buttonSelectionActive = true;
      listNav.selected = selectedIndex;
      listNav.top = topIndex;
      listNav.visibleRows = visibleRows;
      listNav.follow(MENU_ENTRY_COUNT);
      topIndex = listNav.top;
    }
    requestUpdate();
  });

  buttonNavigator.onPrevious([this] {
    {
      RenderLock lock(*this);
      selectedIndex = ButtonNavigator::previousIndex(selectedIndex, MENU_ENTRY_COUNT);
      buttonSelectionActive = true;
      listNav.selected = selectedIndex;
      listNav.top = topIndex;
      listNav.visibleRows = visibleRows;
      listNav.follow(MENU_ENTRY_COUNT);
      topIndex = listNav.top;
    }
    requestUpdate();
  });
}

void NetworkModeSelectionActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<NetworkModeSelectionActivity*>(user)->buildListScreen(screen);
}

void NetworkModeSelectionActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Content below the GUI.drawHeader band, above the button hints.
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::listTop(renderer, mappedInput)), 0,
                                 static_cast<int16_t>(UITheme::getButtonHintsReserve(renderer)), 0});

  std::vector<fui::ListItem> items;
  items.reserve(MENU_ENTRY_COUNT);
  for (int i = 0; i < MENU_ENTRY_COUNT; i++) {
    const auto& entry = MENU_ENTRIES[i];
    fui::ListItem item;
    item.label = I18N.get(entry.label);
    item.subtitle = I18N.get(entry.description);
    if (MenuPage::applies(renderer)) {
      item.icon = fui::bitmapFromIcon(menuIcon(entry.mode));
    } else if (entry.mode == NetworkMode::USB_DRIVE) {
      item.icon = fui::bitmapFromIcon(icon_usb_32);
    } else {
      item.icon = listIconFor(entry.icon, 32);  // subtitle rows carry the larger icon
    }
    item.actionValue = static_cast<int16_t>(i);
    items.push_back(item);
  }

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.labelText = screen.theme().bodyText;
  props.labelText.bold = true;
  useMenuPageLabels(props, renderer);
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.bold = false;
  props.subtitleText.maxLines = 2;
  props.rowGap = 10;
  const auto rows = configureUiList(props, screen.theme(), screen.body(), UiListRowType::WithSubtitle);
  visibleRows = rows > 0 ? rows : 1;
  listNav.selected = buttonSelectionActive ? selectedIndex : -1;
  listNav.top = topIndex;
  listNav.visibleRows = visibleRows;
  listNav.syncToProps(screen.body(), props.rowHeight, props.rowGap, MENU_ENTRY_COUNT, props);
  topIndex = listNav.top;
  screen.list(props);
  topIndex = listNav.top;
}

void NetworkModeSelectionActivity::render(RenderLock&&) {
  // Header via GUI.drawHeader (already FreeInkUI-themed) for the battery
  // indicator; the rest of the screen renders through the app.
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  ui.closeRouting();
  for (int pass = 0; pass < 8; ++pass) {
    // Wrapped rows can move the viewport after layout. Erase the previous pass
    // before drawing the corrected list.
    renderer.clearScreen();
    if (mappedInput.hasTouchHardware()) {
      TouchHeaderBackButton::draw(renderer, ui.target, header, tr(STR_FILE_TRANSFER), false);
    } else {
      GUI.drawHeader(renderer, header, tr(STR_FILE_TRANSFER));
    }
    ui.render();
    if (!listNav.consumeRebuildNeeded()) break;
  }

  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer(screenTransitionRefresh.modeFor(0));
}

void NetworkModeSelectionActivity::onModeSelected(NetworkMode mode) {
  setResult(NetworkModeResult{mode});
  finish();
}

void NetworkModeSelectionActivity::onCancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
