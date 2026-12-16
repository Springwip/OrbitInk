// R3 Settings root (07-settings): the seven category rows shown before the setting lists.
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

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
#include "util/ButtonNavigator.h"

namespace {
using namespace OrbitInkTokens;
using OrbitInkUi::Align;

// Rows as in R3 07-settings: the first title box at y 149, one row every 76 reference px.
constexpr int kRowCount = 7;
constexpr int kFirstRowTop = 149;
constexpr int kRowStep = 76;
enum Row : int { RowDisplay = 0, RowReading, RowControls, RowBookOrbit, RowSystem, RowDiagnostics, RowAbout };

struct RowSpec {
  const freeink::Icon* icon;
  StrId title;
  StrId subtitle;
};

const RowSpec& rowSpec(const int row) {
  static const RowSpec rows[kRowCount] = {
      {&ORBITINK_ICON(display), StrId::STR_CAT_DISPLAY, StrId::STR_SETTINGS_R3_DISPLAY_SUB},
      {&ORBITINK_ICON(book), StrId::STR_SETTINGS_R3_READING, StrId::STR_SETTINGS_R3_READING_SUB},
      {&ORBITINK_ICON(controls), StrId::STR_SETTINGS_R3_CONTROLS, StrId::STR_SETTINGS_R3_CONTROLS_SUB},
      {&ORBITINK_ICON(sync), StrId::STR_BOOKORBIT, StrId::STR_SETTINGS_R3_BOOKORBIT_SUB},
      {&ORBITINK_ICON(settings), StrId::STR_CAT_SYSTEM, StrId::STR_SETTINGS_R3_SYSTEM_SUB},
      {&ORBITINK_ICON(diagnostics), StrId::STR_DIAGNOSTICS, StrId::STR_SETTINGS_R3_DIAGNOSTICS_SUB},
      {&ORBITINK_ICON(info), StrId::STR_ABOUT, StrId::STR_SETTINGS_R3_ABOUT_SUB},
  };
  return rows[row];
}

// Below this step a row's subtitle would run into its rule: rows then show their title only.
constexpr int kMinFullRowStep = 70;

// One row every 76 reference px while all seven fit above the navigation bar; a screen
// calibration wider than the default shortens the screen, and then the rows close up
// rather than the last ones (About, the way to updates) dropping out (D6).
int rowStep(const GfxRenderer& renderer) {
  const int fitted = (OrbitNavBar::top(renderer) - r3(kFirstRowTop) + r3(5)) / kRowCount;
  return fitted < r3(kRowStep) ? fitted : r3(kRowStep);
}

int rowTop(const GfxRenderer& renderer, const int row) { return r3(kFirstRowTop) + row * rowStep(renderer); }

// The touch band of a row: from 5 px above its title box down to its rule (144-220 on the A4).
Rect rowRect(const GfxRenderer& renderer, const int row) {
  return Rect{kMargin, rowTop(renderer, row) - r3(5), renderer.getScreenWidth() - 2 * kMargin, rowStep(renderer)};
}

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

// The tab a category row opens (Display, Reader, Controls, System); -1 for BookOrbit.
int tabForRow(const int row) {
  switch (row) {
    case RowDisplay:
    case RowReading:
    case RowControls:
      return row;
    case RowBookOrbit:
      return -1;
    default:
      return 3;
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
  requestUpdate();
}

void SettingsActivity::openR3Row(const int row) {
  if (row < 0 || row >= kRowCount) return;
  r3RootFocus = row;
  if (row == RowBookOrbit) {
    // BookOrbit has its own settings screen; Back from it lands on these rows again.
    startActivityForResult(std::make_unique<BookOrbitSettingsActivity>(renderer, mappedInput),
                           [this](const ActivityResult&) {
                             SETTINGS.saveToFile();
                             requestUpdate();
                           });
    return;
  }
  r3OpenRow = row;
  r3RootShown = false;
  enterCategory(tabForRow(row));
  if (row == RowDiagnostics) {
    openSubmenu(SettingAction::SystemDiagnostics);
  } else if (row == RowAbout) {
    r3UpdatesList = false;
    openSubmenu(SettingAction::SystemFirmware);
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
  // Diagnostics and About open straight into a System submenu: that list is their root.
  return parentSubmenu == SettingAction::None &&
         ((r3OpenRow == RowDiagnostics && activeSubmenu == SettingAction::SystemDiagnostics) ||
          (r3OpenRow == RowAbout && activeSubmenu == SettingAction::SystemFirmware));
}

const char* SettingsActivity::headerTitle() const {
  if (!r3Layout || r3RootShown || isFileBrowserView()) return tr(STR_SETTINGS_TITLE);
  if (r3OpenRow == RowDiagnostics || r3OpenRow == RowAbout) {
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
      return I18N.get(rowSpec(RowSystem).title);
  }
}

int SettingsActivity::r3RootRowsShown() const {
  int shown = 0;
  for (int row = 0; row < kRowCount; row++) {
    const Rect band = rowRect(renderer, row);
    if (band.y + band.height <= OrbitNavBar::top(renderer)) ++shown;
  }
  return shown;
}

void SettingsActivity::renderR3Root() {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeading(renderer, tr(STR_SETTINGS_TITLE), tr(STR_SETTINGS_R3_SUBTITLE));

  const int step = rowStep(renderer);
  const bool withSubtitles = step >= r3(kMinFullRowStep);
  for (int row = 0; row < kRowCount; row++) {
    const int top = rowTop(renderer, row);
    const auto at = [top](const int reference) { return top + r3(reference) - r3(kFirstRowTop); };
    const RowSpec& spec = rowSpec(row);
    const Rect text{r3(70), 0, r3(480) - r3(70), 0};
    // The rule keeps its distance to the next row's top when the rows close up.
    const int ruleY = at(218) - (r3(kRowStep) - step);
    if (withSubtitles) {
      drawLucideIcon(renderer, *spec.icon, r3(28), at(169));
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{text.x, at(149), text.width, r3Span(149, 33)}, at(173),
                           I18N.get(spec.title), Align::Start, EpdFontFamily::BOLD);
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{text.x, at(184), text.width, r3Span(184, 31)}, at(205),
                           I18N.get(spec.subtitle));
      drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), width - r3(552) + r3(496), at(169));
    } else {
      // Title only, centred in the shorter row.
      const int centre = (top - r3(5) + ruleY) / 2;
      drawLucideIcon(renderer, *spec.icon, r3(28), centre);
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{text.x, centre - r3(16), text.width, r3(33)}, centre + r3(8),
                           I18N.get(spec.title), Align::Start, EpdFontFamily::BOLD);
      drawLucideIcon(renderer, ORBITINK_ICON(chevron_right), width - r3(552) + r3(496), centre);
    }
    OrbitInkUi::drawRule(renderer, kMargin, ruleY, width - 2 * kMargin);
    if (row == r3RootFocus && r3FocusVisible) {
      const Rect box = rowRect(renderer, row);
      renderer.drawRoundedRect(box.x - r3(4), box.y + r3(2), box.width + 2 * r3(4), box.height - r3(4), 2,
                               kButtonRadius, true);
    }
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
            activityManager.goToBookOrbitCatalog();
            break;
          default:
            break;  // Settings is this screen
        }
        return true;
      }
      return true;
    }
    for (int row = 0; row < kRowCount; row++) {
      if (inside(rowRect(renderer, row), x, y)) {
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
    requestUpdate();
  });
  buttonNavigator.onRelease(previousButtons, [this] {
    if (r3FocusVisible) r3RootFocus = ButtonNavigator::previousIndex(r3RootFocus, kRowCount);
    r3FocusVisible = true;
    requestUpdate();
  });
  return true;
}

bool SettingsActivity::r3UpdatesShown() const {
  return r3Layout && !r3RootShown && !r3UpdatesList && r3OpenRow == RowAbout &&
         activeSubmenu == SettingAction::SystemFirmware && parentSubmenu == SettingAction::None;
}

bool SettingsActivity::r3StepBack() {
  if (r3Layout && r3UpdatesList && r3OpenRow == RowAbout && activeSubmenu == SettingAction::SystemFirmware) {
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
