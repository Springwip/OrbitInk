// The OrbitInk Settings root: three sections of rows shown before the setting lists (beta.4).
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "BookOrbitSettingsActivity.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SettingsActivity.h"
#include "UpdatesR3.h"
#include "activities/ActivityManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/OrbitNavBar.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "network/WifiUtils.h"
#include "util/ButtonNavigator.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// The Settings root (beta.4 concept): three sections, each a label in spaced capitals with a
// rule, over rows of an icon, a label, an optional value at the right and a chevron. The
// focus (buttons) inverts its row. Reference px: the first section label's baseline at 134,
// a section label line of 34, rows of 58. The rows no longer close up to fit above the
// navigation (A4 physical review: too dense): the list scrolls, by a swipe or with the focus.
constexpr int kRowCount = 13;
constexpr int kSectionCount = 3;
constexpr int kFirstSectionTop = 110;
constexpr int kSectionHeight = 34;
constexpr int kRowStep = 58;
// Every setting sits in a family (beta.4 arbitration: no catch-all row). Reading: the reader,
// the display, navigation and the reading statistics. Connections: Wi-Fi, BookOrbit and the
// other services (KOReader sync, OPDS catalogs, plugins). System: language, the device (name,
// sleep, clock, keyboards, Wi-Fi power), storage (files, cache, settings backups), updates,
// diagnostics (the diagnostics centre, sync history and check, logs) and About.
enum Row : int {
  RowReading = 0,
  RowDisplay,
  RowControls,
  RowStats,
  RowWifi,
  RowBookOrbit,
  RowServices,
  RowLanguage,
  RowDevice,
  RowStorage,
  RowUpdates,
  RowDiagnostics,
  RowAbout,
};
// The first row of each section.
constexpr int kSectionFirstRow[kSectionCount + 1] = {RowReading, RowWifi, RowLanguage, kRowCount};
constexpr StrId kSectionTitle[kSectionCount] = {StrId::STR_SETTINGS_SECTION_READING,
                                                StrId::STR_SETTINGS_SECTION_CONNECTIONS, StrId::STR_CAT_SYSTEM};

struct RowSpec {
  const freeink::Icon* icon;
  StrId title;
};

const RowSpec& rowSpec(const int row) {
  static const RowSpec rows[kRowCount] = {
      {&ORBITINK_ICON(book), StrId::STR_SETTINGS_R3_READING},
      {&ORBITINK_ICON(light), StrId::STR_CAT_DISPLAY},
      {&ORBITINK_ICON(controls), StrId::STR_SETTINGS_ROOT_NAVIGATION},
      {&ORBITINK_ICON(stats), StrId::STR_READING_STATS},
      {&ORBITINK_ICON(wifi), StrId::STR_SETTINGS_ROOT_WIFI},
      {&ORBITINK_ICON(bookorbit), StrId::STR_BOOKORBIT},
      {&ORBITINK_ICON(collections), StrId::STR_SETTINGS_ROOT_SERVICES},
      {&ORBITINK_ICON(web), StrId::STR_LANGUAGE},
      {&ORBITINK_ICON(display), StrId::STR_SYSTEM_DEVICE},
      {&ORBITINK_ICON(storage), StrId::STR_SETTINGS_ROOT_STORAGE},
      {&ORBITINK_ICON(refresh), StrId::STR_SETTINGS_ROOT_UPDATES},
      {&ORBITINK_ICON(diagnostics), StrId::STR_DIAGNOSTICS},
      {&ORBITINK_ICON(info), StrId::STR_ABOUT},
  };
  return rows[row];
}

int sectionOf(const int row) {
  int section = 0;
  while (section + 1 < kSectionCount && row >= kSectionFirstRow[section + 1]) section++;
  return section;
}

// One row every 58 reference px on every screen; what does not fit above the navigation is
// reached by scrolling (rowTop() is in content coordinates, before the scroll).
int rowStep(const GfxRenderer&) { return r3(kRowStep); }

// The visible band of the list: from the first section label to just above the navigation.
int viewTop() { return r3(kFirstSectionTop); }
int viewBottom(const GfxRenderer& renderer) { return OrbitNavBar::top(renderer) - r3(4); }

int sectionTop(const GfxRenderer& renderer, const int section) {
  return r3(kFirstSectionTop) + section * r3(kSectionHeight) + kSectionFirstRow[section] * rowStep(renderer);
}

int rowTop(const GfxRenderer& renderer, const int row) {
  const int section = sectionOf(row);
  return sectionTop(renderer, section) + r3(kSectionHeight) + (row - kSectionFirstRow[section]) * rowStep(renderer);
}

// The touch band of a row, rule to rule, on the screen for a given scroll.
Rect rowRect(const GfxRenderer& renderer, const int row, const int scroll = 0) {
  return Rect{kMargin, rowTop(renderer, row) - scroll, renderer.getScreenWidth() - 2 * kMargin, rowStep(renderer)};
}

// Scrolled, the list keeps the label of the section it shows at the top of the band, so the
// rows start one label lower.
int rowsTop(const int scroll) { return viewTop() + (scroll > 0 ? r3(kSectionHeight) : 0); }

// How far the list scrolls at most: the last row's bottom on the navigation's edge.
int maxScroll(const GfxRenderer& renderer) {
  const int contentBottom = rowTop(renderer, kRowCount - 1) + rowStep(renderer);
  const int overflow = contentBottom - viewBottom(renderer);
  if (overflow <= 0) return 0;
  // Rounded up so a whole row starts under the kept section label: the spare room goes to
  // the bottom, not to a gap under the label.
  for (int row = 0; row < kRowCount; row++) {
    const int scroll = rowTop(renderer, row) - rowsTop(1);
    if (scroll >= overflow) return scroll;
  }
  return overflow;
}

// A row drawn and touchable only when whole inside the visible band.
bool rowVisible(const GfxRenderer& renderer, const int row, const int scroll) {
  const Rect band = rowRect(renderer, row, scroll);
  return band.y >= rowsTop(scroll) && band.y + band.height <= viewBottom(renderer);
}

// The scroll that shows `row` whole, moving as little as possible from `scroll`. A row first
// in its section also brings its section label into view.
int scrollToShow(const GfxRenderer& renderer, const int row, const int scroll) {
  const int section = sectionOf(row);
  const int top = (row == kSectionFirstRow[section] ? sectionTop(renderer, section) : rowTop(renderer, row));
  const int bottom = rowTop(renderer, row) + rowStep(renderer);
  int next = scroll;
  if (top - next < rowsTop(next)) next = top == sectionTop(renderer, 0) ? 0 : top - rowsTop(1);
  if (bottom - next > viewBottom(renderer)) next = bottom - viewBottom(renderer);
  return std::clamp(next, 0, maxScroll(renderer));
}

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

// The tab a category row opens (Display, Reader, Controls, System); -1 for the others.
int tabForRow(const int row) {
  switch (row) {
    case RowDisplay:
      return 0;
    case RowReading:
      return 1;
    case RowControls:
      return 2;
    case RowStats:
    case RowServices:
    case RowDevice:
    case RowStorage:
    case RowUpdates:
    case RowDiagnostics:
    case RowAbout:
      return 3;
    default:
      return -1;
  }
}

// The value a row shows at its right: the Wi-Fi state and the interface language.
const char* rowValue(const int row) {
  if (row == RowWifi) return hasActiveStationWifiConnection() ? tr(STR_SETTINGS_ROOT_CONNECTED) : nullptr;
  if (row == RowLanguage) return I18N.getLanguageName(I18N.getLanguage());
  return nullptr;
}
}  // namespace

int SettingsActivity::r3RowForTab(const int tab) {
  switch (tab) {
    case 0:
      return RowDisplay;
    case 1:
      return RowReading;
    case 2:
      return RowControls;
    default:
      return RowDevice;
  }
}

namespace {
// The System list each family row opens straight into (None: a category or its own screen).
SettingAction submenuForRow(const int row) {
  switch (row) {
    case RowStats:
      return SettingAction::SystemReadingStats;
    case RowServices:
      return SettingAction::SystemServices;
    case RowDevice:
      return SettingAction::SystemDevice;
    case RowStorage:
      return SettingAction::SystemFilesCache;
    case RowDiagnostics:
      return SettingAction::SystemDiagnostics;
    case RowUpdates:
    case RowAbout:
      return SettingAction::SystemFirmware;
    default:
      return SettingAction::None;
  }
}
}  // namespace

bool SettingsActivity::r3LayoutApplies() const {
  return !isFileBrowserView() && mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
         renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
}

void SettingsActivity::showR3Root() {
  activeSubmenu = SettingAction::None;
  parentSubmenu = SettingAction::None;
  selectedSettingIndex = 0;
  topIndex = 0;
  r3RootShown = true;
  r3RootFocus = r3OpenRow;
  // Back from a row comes back to the list as it was scrolled, that row in view.
  r3RootScroll = scrollToShow(renderer, r3OpenRow, r3RootScroll);
  requestUpdate();
}

void SettingsActivity::openR3Row(const int row) {
  if (row < 0 || row >= kRowCount) return;
  r3RootFocus = row;
  switch (row) {
    case RowBookOrbit:
      // BookOrbit has its own settings screen; Back from it lands on these rows again.
      startActivityForResult(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInput),
                             [this](const ActivityResult&) {
                               SETTINGS.saveToFile();
                               requestUpdate();
                             });
      return;
    case RowWifi:
      // Wi-Fi and the language open over these rows, which they come back to.
      openNetworkSettings();
      return;
    case RowLanguage:
      openLanguagePicker();
      return;
    default:
      break;
  }
  r3OpenRow = row;
  r3RootShown = false;
  enterCategory(tabForRow(row));
  if (row == RowUpdates || row == RowAbout) {
    // Updates is the R3 updates page; About goes straight to its list (release notes, About).
    r3UpdatesList = row == RowAbout;
    openSubmenu(SettingAction::SystemFirmware);
  } else if (submenuForRow(row) != SettingAction::None) {
    openSubmenu(submenuForRow(row));
  } else {
    // Start on the first real row: the R3 category view has no tab band to focus.
    selectedSettingIndex = 1;
    while (selectedSettingIndex <= settingsCount &&
           (*currentSettings)[selectedSettingIndex - 1].type == SettingType::SECTION_HEADER) {
      selectedSettingIndex++;
    }
    if (selectedSettingIndex > settingsCount) selectedSettingIndex = settingsCount > 0 ? 1 : 0;
  }
  // A tap leaves no highlight in the list; a button press keeps the focus visible.
  showSettingSelection = r3FocusVisible;
  if (!r3FocusVisible) selectedSettingIndex = 0;  // the first button press lands on the first row
  topIndex = 0;
  requestUpdate();
}

bool SettingsActivity::r3BackReturnsToRoot() const {
  if (!r3Layout || r3RootShown) return false;
  if (activeSubmenu == SettingAction::None) return true;
  // Storage, Updates and About open straight into a System submenu: that list is their root.
  return parentSubmenu == SettingAction::None && submenuForRow(r3OpenRow) != SettingAction::None &&
         activeSubmenu == submenuForRow(r3OpenRow);
}

const char* SettingsActivity::headerTitle() const {
  if (!r3Layout || r3RootShown || isFileBrowserView()) return tr(STR_SETTINGS_TITLE);
  if (submenuForRow(r3OpenRow) != SettingAction::None && r3BackReturnsToRoot()) {
    // "Statistiques de lecture" is too long for the display font: the page says "Statistiques".
    if (r3OpenRow == RowStats) return tr(STR_HOME_STATS);
    if (selectedCategoryIndex == 3) return I18N.get(rowSpec(r3OpenRow).title);
  }
  // A sub-page (Éclairage, Police…) is titled by its own name, not its category's.
  if (!r3BackReturnsToRoot() && activeSubmenu != SettingAction::None) {
    const StrId submenuTitle = activeSubmenuTitleId();
    if (submenuTitle != StrId::STR_NONE_OPT) return I18N.get(submenuTitle);
  }
  switch (selectedCategoryIndex) {
    case 0:
      return I18N.get(rowSpec(RowDisplay).title);
    case 1:
      return I18N.get(rowSpec(RowReading).title);
    case 2:
      return I18N.get(rowSpec(RowControls).title);
    default:
      return I18N.get(rowSpec(RowDevice).title);
  }
}

int SettingsActivity::r3RootRowCount() { return kRowCount; }

// The rows a swipe or the focus can bring whole into view: each scroll a swipe stops at.
int SettingsActivity::r3RootRowsShown() const {
  int shown = 0;
  for (int row = 0; row < kRowCount; row++) {
    for (int scroll = 0;; scroll = r3NextScroll(scroll, true)) {
      if (rowVisible(renderer, row, scroll)) {
        ++shown;
        break;
      }
      if (scroll >= maxScroll(renderer)) break;
    }
  }
  return shown;
}

// One swipe: a screen of rows less one, so the last row seen stays in view.
int SettingsActivity::r3NextScroll(const int scroll, const bool forward) const {
  const int page = std::max(rowStep(renderer), viewBottom(renderer) - viewTop() - rowStep(renderer));
  return std::clamp(scroll + (forward ? page : -page), 0, maxScroll(renderer));
}

void SettingsActivity::renderR3Root() {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int right = width - kMargin;
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_SETTINGS_TITLE), nullptr);

  const int rule = OrbitInkTokens::r3(1) > 1 ? 2 : 1;
  r3RootScroll = std::clamp(r3RootScroll, 0, maxScroll(renderer));
  const int scroll = r3RootScroll;
  // The section of the first row shown: its label stays at the top while it scrolls away.
  int pinned = -1;
  for (int row = 0; scroll > 0 && row < kRowCount; row++) {
    if (rowVisible(renderer, row, scroll)) {
      pinned = sectionOf(row);
      break;
    }
  }
  for (int section = 0; section < kSectionCount; section++) {
    // The label in spaced capitals, then a rule from its end to the right margin.
    int top = sectionTop(renderer, section) - scroll;
    if (section == pinned && top < rowsTop(scroll))
      top = viewTop();
    else if (top < rowsTop(scroll) || top + r3(kSectionHeight) > viewBottom(renderer))
      continue;
    const int baseline = top + r3(26);
    const char* label = I18N.get(kSectionTitle[section]);
    const int labelWidth =
        OrbitInkUi::drawCaps(renderer, SMALL_FONT_ID, Rect{kMargin, top, width - 2 * kMargin, r3(kSectionHeight)},
                             baseline, label, r3(2), Align::Start, EpdFontFamily::REGULAR);
    const int ruleX = std::min(right - r3(40), kMargin + labelWidth + r3(14));
    renderer.fillRect(ruleX, baseline - r3(5), right - ruleX, rule);
  }
  const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
  for (int row = 0; row < kRowCount; row++) {
    if (!rowVisible(renderer, row, scroll)) continue;
    const Rect band = rowRect(renderer, row, scroll);
    const RowSpec& spec = rowSpec(row);
    const bool focused = row == r3RootFocus && r3FocusVisible;
    if (focused) renderer.fillRect(band.x - r3(6), band.y, band.width + 2 * r3(6), band.height);
    const int middle = band.y + band.height / 2;
    drawLucideIcon(renderer, *spec.icon, band.x + r3(4), middle - spec.icon->h / 2, !focused);
    const int textX = band.x + r3(4) + spec.icon->w + r3(18);
    const int baseline = middle + renderer.getFontAscenderSize(UI_12_FONT_ID) * 2 / 5;
    const char* value = rowValue(row);
    int textRight = right - chevron.w - r3(12);
    if (value && value[0]) {
      const int valueWidth = std::min(r3(200), renderer.getTextWidth(UI_10_FONT_ID, value));
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textRight - valueWidth, band.y, valueWidth, band.height},
                           middle + renderer.getFontAscenderSize(UI_10_FONT_ID) * 2 / 5, value, Align::End,
                           EpdFontFamily::REGULAR, !focused);
      textRight -= valueWidth + r3(12);
    }
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{textX, band.y, textRight - textX, band.height}, baseline,
                         I18N.get(spec.title), Align::Start, EpdFontFamily::REGULAR, !focused);
    drawLucideIcon(renderer, chevron, right - chevron.w, middle - chevron.h / 2, !focused);
    // A thin rule between the rows of a section.
    const int section = sectionOf(row);
    if (row + 1 < kSectionFirstRow[section + 1] && !focused && !(row + 1 == r3RootFocus && r3FocusVisible)) {
      renderer.fillRect(band.x, band.y + band.height - 1, band.width, 1);
    }
  }
  // Where the visible rows sit in the whole list, as the Library's scroll bar: a thin track
  // at the right edge and its thumb, only when the list scrolls.
  const int most = maxScroll(renderer);
  if (most > 0) {
    const int trackTop = viewTop();
    const int trackHeight = viewBottom(renderer) - trackTop;
    const int content = trackHeight + most;
    const int thumb = std::max(r3(24), trackHeight * trackHeight / content);
    const int thumbTop = trackTop + (trackHeight - thumb) * scroll / most;
    // Inside the viewable area: a wide screen calibration hides a border at the edge.
    int insets[4]{};
    renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
    const int x = width - insets[1] - r3(8);
    renderer.fillRect(x + 1, trackTop, 1, trackHeight);
    renderer.fillRect(x, thumbTop, r3(3), thumb);
  }
  // The main navigation is always there, also when Settings opened over another screen (the
  // quick menu, the reader): Back still returns to that screen.
  OrbitNavBar::draw(renderer, OrbitNavBar::Destination::Settings);
  renderer.displayBuffer();
}

bool SettingsActivity::handleR3RootInput() {
  if (!r3RootShown) return false;

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    r3FocusVisible = false;
    if (y >= OrbitNavBar::top(renderer)) {
      for (int i = 0; i < static_cast<int>(OrbitNavBar::Destination::Count); i++) {
        if (!inside(OrbitNavBar::cell(renderer, i), x, y)) continue;
        switch (static_cast<OrbitNavBar::Destination>(i)) {
          case OrbitNavBar::Destination::Home:
            SETTINGS.saveToFile();
            onGoHome();
            break;
          case OrbitNavBar::Destination::Library:
            SETTINGS.saveToFile();
            activityManager.goToLibraryTab();
            break;
          case OrbitNavBar::Destination::Catalog:
            SETTINGS.saveToFile();
            activityManager.goToBookOrbitHub();
            break;
          default:
            break;  // Settings is this screen
        }
        return true;
      }
      return true;
    }
    for (int row = 0; row < kRowCount; row++) {
      if (rowVisible(renderer, row, r3RootScroll) && inside(rowRect(renderer, row, r3RootScroll), x, y)) {
        openR3Row(row);
        return true;
      }
    }
    return true;
  }

  if (dismissOnUpSwipe && mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up &&
      mappedInput.wasBottomEdgeUpSwipe()) {
    SETTINGS.saveToFile();
    finishToParent();
    return true;
  }

  // A vertical swipe in the list scrolls it a screen (less one row) at a time.
  const MappedInputManager::SwipeDir swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int next = r3NextScroll(r3RootScroll, swipe == MappedInputManager::SwipeDir::Up);
    if (next != r3RootScroll) {
      r3RootScroll = next;
      requestUpdate();
    }
    return true;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    closeRootSettings();
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    r3FocusVisible = true;
    openR3Row(r3RootFocus);
    return true;
  }

  const bool classicNavigation = SETTINGS.menuNavigation == CrossPointSettings::MENU_NAV_CLASSIC;
  const auto up = mappedInput.menuButton(MappedInputManager::Button::Up);
  const auto down = mappedInput.menuButton(MappedInputManager::Button::Down);
  const auto previousButtons = classicNavigation ? ButtonNavigator::getPreviousButtons() : std::array{up, up};
  const auto nextButtons = classicNavigation ? ButtonNavigator::getNextButtons() : std::array{down, down};
  buttonNavigator.onRelease(nextButtons, [this] {
    if (r3FocusVisible) r3RootFocus = ButtonNavigator::nextIndex(r3RootFocus, kRowCount);
    r3FocusVisible = true;
    r3RootScroll = scrollToShow(renderer, r3RootFocus, r3RootScroll);
    requestUpdate();
  });
  buttonNavigator.onRelease(previousButtons, [this] {
    if (r3FocusVisible) r3RootFocus = ButtonNavigator::previousIndex(r3RootFocus, kRowCount);
    r3FocusVisible = true;
    r3RootScroll = scrollToShow(renderer, r3RootFocus, r3RootScroll);
    requestUpdate();
  });
  return true;
}

bool SettingsActivity::r3UpdatesShown() const {
  return r3Layout && !r3RootShown && !r3UpdatesList && r3OpenRow == RowUpdates &&
         activeSubmenu == SettingAction::SystemFirmware && parentSubmenu == SettingAction::None;
}

bool SettingsActivity::r3StepBack() {
  if (r3Layout && r3UpdatesList && r3OpenRow == RowUpdates && activeSubmenu == SettingAction::SystemFirmware) {
    r3UpdatesList = false;
    requestUpdate();
    return true;
  }
  if (!r3BackReturnsToRoot()) return false;
  showR3Root();
  return true;
}

void SettingsActivity::runFirmwareEntry(const StrId nameId) {
  for (int i = 0; i < settingsCount; i++) {
    if ((*currentSettings)[i].nameId != nameId) continue;
    selectedSettingIndex = i + 1;
    // The same path as the row in the list: the channel picker, the online or SD update,
    // or the previous-version check.
    toggleCurrentSetting();
    requestUpdate();
    return;
  }
  LOG_ERR("SET", "Firmware entry %d missing", static_cast<int>(nameId));
}

bool SettingsActivity::handleR3UpdatesInput() {
  if (!r3UpdatesShown()) return false;
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    switch (UpdatesR3::hitTest(renderer, x, y, false, true)) {
      case UpdatesR3::Hit::Back:
        showR3Root();
        break;
      case UpdatesR3::Hit::More:
        r3UpdatesList = true;
        selectedSettingIndex = 0;
        showSettingSelection = false;
        topIndex = 0;
        requestUpdate();
        break;
      case UpdatesR3::Hit::Channel:
        runFirmwareEntry(StrId::STR_UPDATE_CHANNEL);
        break;
      case UpdatesR3::Hit::Rollback:
        runFirmwareEntry(StrId::STR_FIRMWARE_ROLLBACK);
        break;
      case UpdatesR3::Hit::Check:
        runFirmwareEntry(StrId::STR_CHECK_UPDATES);
        break;
      default:
        break;
    }
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    showR3Root();
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    runFirmwareEntry(StrId::STR_CHECK_UPDATES);
    return true;
  }
  // Down shows the full firmware list (SD card update, release notes, About).
  const auto down = mappedInput.menuButton(MappedInputManager::Button::Down);
  buttonNavigator.onRelease({down, down}, [this] {
    r3UpdatesList = true;
    selectedSettingIndex = 1;
    showSettingSelection = true;
    requestUpdate();
  });
  return true;
}
