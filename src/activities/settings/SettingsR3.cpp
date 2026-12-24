// The OrbitInk Settings root: three sections of rows shown before the setting lists (beta.4).
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "AboutActivity.h"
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

// The Settings root: three groups of rows of 74 px, a 26/32 px icon at the left margin, the
// label in bodyBold from x 63, an optional value in the small role and a 20/25 px chevron at
// x 505, a 1 px rule on the row's last line. All coordinates are A4 reference px.
//
// The A4 shows one group at a time under text tabs: every group fits its screen, nothing
// scrolls. The taller Metalio shows the three groups in one list, each under its label, that
// scrolls by whole rows with a 2 px rail at x 535.
#if ORBITINK_UI_DENSITY_HIGH
constexpr bool kTabbed = false;
#else
constexpr bool kTabbed = true;
#endif
constexpr int kRowCount = 14;
constexpr int kSectionCount = 3;
constexpr int kFirstSectionTop = 124;
constexpr int kSectionHeight = 34;
constexpr int kSectionToRow = 38;  // a group label's top to its first row
constexpr int kSectionGap = 12;    // a group's last row to the next label
constexpr int kRowStep = 74;
Rect tabBar(const GfxRenderer& renderer) {
  return Rect{kMargin, kTabsTop, renderer.getScreenWidth() - 2 * kMargin, kTabsHeight};
}
constexpr int kTabRowsTop = 169;  // the first row under the tabs
// Every setting sits in one of 14 categories (RFC-0001 settings hierarchy, no catch-all).
enum Row : int {
  RowReading = 0,
  RowDisplay,
  RowControls,
  RowStats,
  RowWifi,
  RowBookOrbit,
  RowTransfers,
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

// "Expérience de lecture" is a group label; its tab says "Lecture".
constexpr StrId kTabTitle[kSectionCount] = {StrId::STR_SETTINGS_R3_READING, StrId::STR_SETTINGS_SECTION_CONNECTIONS,
                                            StrId::STR_CAT_SYSTEM};

struct RowSpec {
  const freeink::Icon* icon;
  StrId title;
};

const RowSpec& rowSpec(const int row) {
  static const RowSpec rows[kRowCount] = {
      {&ORBITINK_ICON(book), StrId::STR_SETTINGS_R3_READING},
      {&ORBITINK_ICON(display), StrId::STR_CAT_DISPLAY},
      {&ORBITINK_ICON(controls), StrId::STR_CAT_CONTROLS},
      {&ORBITINK_ICON(stats), StrId::STR_SETTINGS_ROOT_STATS},
      {&ORBITINK_ICON(wifi), StrId::STR_SETTINGS_ROOT_WIFI},
      {&ORBITINK_ICON(cloud_sync), StrId::STR_BOOKORBIT},
      {&ORBITINK_ICON(transfer), StrId::STR_SETTINGS_ROOT_TRANSFERS},
      {&ORBITINK_ICON(services), StrId::STR_SETTINGS_ROOT_SERVICES},
      {&ORBITINK_ICON(language), StrId::STR_SETTINGS_ROOT_LANGUAGE_TIME},
      {&ORBITINK_ICON(device), StrId::STR_SYSTEM_DEVICE},
      {&ORBITINK_ICON(storage), StrId::STR_SETTINGS_ROOT_STORAGE},
      {&ORBITINK_ICON(update), StrId::STR_SETTINGS_ROOT_UPDATES},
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

// Reference (A4 px, content space) tops of a group label and of a row.
int refSectionTop(const int section) {
  int top = kFirstSectionTop;
  for (int s = 0; s < section; s++) {
    top += kSectionToRow + (kSectionFirstRow[s + 1] - kSectionFirstRow[s]) * kRowStep + kSectionGap;
  }
  return top;
}
int refRowTop(const int row) {
  const int section = sectionOf(row);
  if (kTabbed) return kTabRowsTop + (row - kSectionFirstRow[section]) * kRowStep;
  return refSectionTop(section) + kSectionToRow + (row - kSectionFirstRow[section]) * kRowStep;
}

// Native content-space edges (rounded per edge, so neighbouring rows share their rule).
int sectionTop(const GfxRenderer&, const int section) { return r3(refSectionTop(section)); }
int rowTop(const GfxRenderer&, const int row) { return r3(refRowTop(row)); }
int rowStep(const GfxRenderer&) { return r3(kRowStep); }

// The visible band of the list: y 124 to 12 px above the navigation.
int viewTop() { return r3(kFirstSectionTop); }
int viewBottom(const GfxRenderer& renderer) { return OrbitNavBar::top(renderer) - r3(12); }

// The position in the root is one number, `scroll`: the pixels the list is scrolled by, or
// with tabs the group shown. The touch band of a row on the screen for it.
Rect rowRect(const GfxRenderer& renderer, const int row, const int scroll = 0) {
  const int top = rowTop(renderer, row) - (kTabbed ? 0 : scroll);
  return Rect{kMargin, top, renderer.getScreenWidth() - 2 * kMargin,
              r3(refRowTop(row) + kRowStep) - r3(refRowTop(row))};
}

int contentBottom(const GfxRenderer& renderer) { return r3(refRowTop(kRowCount - 1) + kRowStep); }

// The scroll positions the list stops at: each group label or row top brought to the top of
// the viewport (whole rows only), up to the one that shows the last row.
int maxScroll(const GfxRenderer& renderer) {
  if (kTabbed) return kSectionCount - 1;
  const int overflow = contentBottom(renderer) - viewBottom(renderer);
  if (overflow <= 0) return 0;
  for (int row = 0; row < kRowCount; row++) {
    const int section = sectionOf(row);
    const int top = row == kSectionFirstRow[section] ? sectionTop(renderer, section) : rowTop(renderer, row);
    if (top - viewTop() >= overflow) return top - viewTop();
  }
  return overflow;
}

// A row drawn and touchable only when whole inside the viewport.
bool rowVisible(const GfxRenderer& renderer, const int row, const int scroll) {
  if (kTabbed) return sectionOf(row) == scroll;
  const Rect band = rowRect(renderer, row, scroll);
  return band.y >= viewTop() && band.y + band.height <= viewBottom(renderer);
}

// The scroll that shows `row` whole, moving as little as possible from `scroll`. A row first
// in its section also brings its group label into view.
int scrollToShow(const GfxRenderer& renderer, const int row, const int scroll) {
  const int section = sectionOf(row);
  if (kTabbed) return section;
  const int top = row == kSectionFirstRow[section] ? sectionTop(renderer, section) : rowTop(renderer, row);
  const int bottom = rowTop(renderer, row) + rowRect(renderer, row).height;
  int next = scroll;
  if (top - next < viewTop()) next = top - viewTop();
  if (bottom - next > viewBottom(renderer)) {
    // Down to the first stop that shows the row whole.
    next = bottom - viewBottom(renderer);
    for (int r = 0; r < kRowCount; r++) {
      const int s = sectionOf(r);
      const int stop = (r == kSectionFirstRow[s] ? sectionTop(renderer, s) : rowTop(renderer, r)) - viewTop();
      if (stop >= next) {
        next = stop;
        break;
      }
    }
  }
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
    case RowLanguage:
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
// The entries of the Updates screen the physical buttons walk, top to bottom; the focus starts
// on Check for update, which Confirm runs.
constexpr UpdatesR3::Hit kUpdatesEntries[] = {UpdatesR3::Hit::Installed, UpdatesR3::Hit::Channel, UpdatesR3::Hit::Check,
                                              UpdatesR3::Hit::SdInstall, UpdatesR3::Hit::Rollback};
constexpr int kUpdatesEntryCount = sizeof(kUpdatesEntries) / sizeof(kUpdatesEntries[0]);
constexpr int kUpdatesFirstFocus = 2;

// The System list each family row opens straight into (None: a category or its own screen).
SettingAction submenuForRow(const int row) {
  switch (row) {
    case RowStats:
      return SettingAction::SystemReadingStats;
    case RowServices:
      return SettingAction::SystemServices;
    case RowLanguage:
      return SettingAction::SystemLanguageTime;
    case RowDevice:
      return SettingAction::SystemDevice;
    case RowStorage:
      return SettingAction::SystemFilesCache;
    case RowDiagnostics:
      return SettingAction::SystemDiagnostics;
    case RowUpdates:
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
    case RowAbout: {
      // About: the build and device information, nothing to change. Updates live in Update only.
      auto about = makeUniqueNoThrow<AboutActivity>(renderer, mappedInput);
      if (!about) {
        LOG_ERR("SET", "OOM: About activity");
        return;
      }
      startActivityForResult(std::move(about), [this](const ActivityResult&) { requestUpdate(); });
      return;
    }
    case RowTransfers:
      // The transfer hub (web portal, Calibre, hotspot, USB, OPDS, nearby books and stats).
      SETTINGS.saveToFile();
      activityManager.goToFileTransfer();
      return;
    default:
      break;
  }
  r3OpenRow = row;
  r3RootShown = false;
  enterCategory(tabForRow(row));
  if (row == RowUpdates) {
    r3UpdatesFocus = kUpdatesFirstFocus;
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
  if (kTabbed) return std::clamp(scroll + (forward ? 1 : -1), 0, maxScroll(renderer));
  const int page = std::max(rowStep(renderer), viewBottom(renderer) - viewTop() - rowStep(renderer));
  const int target = std::clamp(scroll + (forward ? page : -page), 0, maxScroll(renderer));
  if (target == 0 || target == maxScroll(renderer)) return target;
  // Stop on a row or group top so the first visible row is whole.
  int best = 0;
  for (int row = 0; row < kRowCount; row++) {
    const int section = sectionOf(row);
    const int stop =
        (row == kSectionFirstRow[section] ? sectionTop(renderer, section) : rowTop(renderer, row)) - viewTop();
    if (stop <= target) best = stop;
  }
  return std::clamp(best, 0, maxScroll(renderer));
}

void SettingsActivity::renderR3Root() {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int right = width - kMargin;
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, tr(STR_SETTINGS_TITLE), false);

  r3RootScroll = std::clamp(r3RootScroll, 0, maxScroll(renderer));
  const int scroll = r3RootScroll;
  const int top = viewTop();
  const int bottom = viewBottom(renderer);
  if (kTabbed) {
    const char* labels[kSectionCount];
    for (int i = 0; i < kSectionCount; i++) labels[i] = I18N.get(kTabTitle[i]);
    OrbitInkUi::drawTabs(renderer, tabBar(renderer), labels, kSectionCount, scroll);
  }
  for (int section = 0; !kTabbed && section < kSectionCount; section++) {
    // The group role (Inter Bold capitals, 10/14 pt) in its 34 px box, the rule at x 376
    // on the label's middle line (beta4.json group0 / group0-rule).
    const int labelTop = sectionTop(renderer, section) - scroll;
    const int labelHeight = r3(refSectionTop(section) + kSectionHeight) - r3(refSectionTop(section));
    // A label is drawn only with its first row, never alone at the foot of the list.
    if (labelTop < top || !rowVisible(renderer, kSectionFirstRow[section], scroll)) continue;
    const Rect box{kMargin, labelTop, r3Span(24, 340), labelHeight};
    OrbitInkUi::drawCaps(renderer, UI_10_FONT_ID, box, labelTop + (labelHeight * 69 + 50) / 100,
                         I18N.get(kSectionTitle[section]), 0, Align::Start, EpdFontFamily::BOLD);
    const int ruleX = r3(376);
    renderer.fillRect(ruleX, labelTop + r3(refSectionTop(section) + 17) - r3(refSectionTop(section)), right - ruleX,
                      kRule);
  }
  const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
  for (int row = 0; row < kRowCount; row++) {
    if (!rowVisible(renderer, row, scroll)) continue;
    const Rect band = rowRect(renderer, row, scroll);
    const RowSpec& spec = rowSpec(row);
    const int ref = refRowTop(row);
    const auto at = [&](const int y) { return band.y + r3(ref + y) - r3(ref); };
    drawLucideIcon(renderer, *spec.icon, kMargin, at(23));
    // The body role; its baseline at 62 % of the row.
    const int baseline = at(46);
    const char* value = rowValue(row);
    // Right-hand positions follow the viewport's right edge (a wide calibration narrows it).
    const auto fromRight = [&](const int reference) { return width - (r3(552) - r3(reference)); };
    int textRight = fromRight(493);
    if (value && value[0]) {
      const int valueWidth = std::min(r3(160), renderer.getTextWidth(SMALL_FONT_ID, value));
      const int valueRight = fromRight(505) - r3(12);
      OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{valueRight - valueWidth, band.y, valueWidth, band.height},
                           baseline, value, Align::End);
      textRight = std::min(textRight, valueRight - valueWidth - r3(12));
    }
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{r3(63), band.y, textRight - r3(63), band.height}, baseline,
                         I18N.get(spec.title), Align::Start, EpdFontFamily::BOLD);
    drawLucideIcon(renderer, chevron, fromRight(505), at(26));
    // Every row closes with the same 1 px black rule (no lighter or thicker divider).
    renderer.fillRect(kMargin, band.y + band.height - kRule, width - 2 * kMargin, kRule);
    if (row == r3RootFocus && r3FocusVisible) OrbitInkUi::drawFocus(renderer, band);
  }
  // The scroll rail (responsive-layouts.md): 2 px at x 535, a black thumb proportional to
  // the visible share, at least 24/30 px; only when the list scrolls.
  const int most = maxScroll(renderer);
  if (!kTabbed && most > 0) {
    const int trackHeight = bottom - top;
    const int content = trackHeight + most;
    const int thumb = std::max(r3(24), trackHeight * trackHeight / content);
    const int thumbTop = top + (trackHeight - thumb) * scroll / most;
    // Inside the viewable area: a wide screen calibration hides a border at the edge.
    int insets[4]{};
    renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
    const int railWidth = r3Span(535, 2);
    const int x = std::min(r3(535), width - insets[1] - r3(8) - railWidth);
    renderer.fillRect(x, thumbTop, railWidth, thumb);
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
    for (int tab = 0; kTabbed && tab < kSectionCount; tab++) {
      if (!inside(OrbitInkUi::tabRect(tabBar(renderer), tab, kSectionCount), x, y)) continue;
      if (tab != r3RootScroll) {
        r3RootScroll = tab;
        r3RootFocus = kSectionFirstRow[tab];
        requestUpdate();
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

  // A vertical swipe scrolls the list a screen (less one row) at a time; with tabs any swipe
  // turns to the group before or after.
  const MappedInputManager::SwipeDir swipe = mappedInput.wasSwipe();
  const bool forward =
      swipe == MappedInputManager::SwipeDir::Up || (kTabbed && swipe == MappedInputManager::SwipeDir::Left);
  const bool backward =
      swipe == MappedInputManager::SwipeDir::Down || (kTabbed && swipe == MappedInputManager::SwipeDir::Right);
  if (forward || backward) {
    const int next = r3NextScroll(r3RootScroll, forward);
    if (next != r3RootScroll) {
      r3RootScroll = next;
      if (kTabbed) r3RootFocus = kSectionFirstRow[next];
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
  return r3Layout && !r3RootShown && r3OpenRow == RowUpdates && activeSubmenu == SettingAction::SystemFirmware &&
         parentSubmenu == SettingAction::None;
}

bool SettingsActivity::r3StepBack() {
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

#ifdef SIMULATOR
void SettingsActivity::simulatorOpenUpdates() { openR3Row(RowUpdates); }
#endif

UpdatesR3::Hit SettingsActivity::r3UpdatesFocusShown() const {
  return r3FocusVisible ? kUpdatesEntries[r3UpdatesFocus] : UpdatesR3::Hit::None;
}

void SettingsActivity::openR3UpdatesEntry(const UpdatesR3::Hit entry) {
  switch (entry) {
    case UpdatesR3::Hit::Back:
      showR3Root();
      break;
    case UpdatesR3::Hit::Installed:
      runFirmwareEntry(StrId::STR_RELEASE_NOTES);
      break;
    case UpdatesR3::Hit::Channel:
      runFirmwareEntry(StrId::STR_UPDATE_CHANNEL);
      break;
    case UpdatesR3::Hit::Check:
      runFirmwareEntry(StrId::STR_CHECK_UPDATES);
      break;
    case UpdatesR3::Hit::SdInstall:
      runFirmwareEntry(StrId::STR_SD_FIRMWARE_UPDATE);
      break;
    case UpdatesR3::Hit::Rollback:
      runFirmwareEntry(StrId::STR_FIRMWARE_ROLLBACK);
      break;
    default:
      break;
  }
}

bool SettingsActivity::handleR3UpdatesInput() {
  if (!r3UpdatesShown()) return false;
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    r3FocusVisible = false;
    openR3UpdatesEntry(UpdatesR3::hitTest(renderer, x, y, false));
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    showR3Root();
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    r3FocusVisible = true;
    openR3UpdatesEntry(kUpdatesEntries[r3UpdatesFocus]);
    return true;
  }
  // As on the root rows: the first press shows the focus, the next ones move it.
  const bool classicNavigation = SETTINGS.menuNavigation == CrossPointSettings::MENU_NAV_CLASSIC;
  const auto up = mappedInput.menuButton(MappedInputManager::Button::Up);
  const auto down = mappedInput.menuButton(MappedInputManager::Button::Down);
  const auto previousButtons = classicNavigation ? ButtonNavigator::getPreviousButtons() : std::array{up, up};
  const auto nextButtons = classicNavigation ? ButtonNavigator::getNextButtons() : std::array{down, down};
  buttonNavigator.onRelease(nextButtons, [this] {
    if (r3FocusVisible) r3UpdatesFocus = ButtonNavigator::nextIndex(r3UpdatesFocus, kUpdatesEntryCount);
    r3FocusVisible = true;
    requestUpdate();
  });
  buttonNavigator.onRelease(previousButtons, [this] {
    if (r3FocusVisible) r3UpdatesFocus = ButtonNavigator::previousIndex(r3UpdatesFocus, kUpdatesEntryCount);
    r3FocusVisible = true;
    requestUpdate();
  });
  return true;
}
