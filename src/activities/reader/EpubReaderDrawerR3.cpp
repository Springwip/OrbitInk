// The reading menu (beta.4 mockup): a bar over the page's top and a panel at its foot, with
// the BookOrbit theme on touch.
#include <GfxRenderer.h>
#include <I18n.h>
#include <OrbitInkHalFrontlight.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "BookOrbitCredentialStore.h"
#include "EpubReaderDrawerActivity.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "ReaderFontLoading.h"
#include "ReaderFontSizeStep.h"
#include "SdCardFontSystem.h"
#include "TtfRenderProfileStore.h"
#include "activities/ActivityManager.h"
#include "activities/settings/TtfRenderOptionsActivity.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/icons/orbitInkIcons.h"
#include "fontIds.h"

namespace fui = freeink::ui;
using namespace OrbitInkTokens;

namespace {
// beta4.json `reader-menu`, A4 reference px, anchored to the screen's foot: the sheet from
// 330 (its rule), the book title and "chapter · percent" at the left with sync, light, more
// and close at the right, two columns of three secondary actions (246 x 58, every 66), then
// Switch book (primary, 504 x 64) and Exit book (text button). The page stays visible above.
constexpr int kPanelRef = 330;
constexpr int kTopIconX[] = {300, 354, 408, 462};  // hit boxes 54 x 64 from y 337, icons +14/+13
constexpr int kGridTop = 425;
constexpr int kGridStep = 66;
constexpr int kGridButtonH = 58;
constexpr int kColumnW = 246;
constexpr int kSecondColumnX = 282;
// The Text pane keeps its bar over the page: the status band, then back and "Text" to 100.
constexpr int kBarBottom = 100;

fui::Rect toUi(const Rect& rect) {
  return fui::Rect{static_cast<int16_t>(rect.x), static_cast<int16_t>(rect.y), static_cast<int16_t>(rect.width),
                   static_cast<int16_t>(rect.height)};
}
}  // namespace

bool EpubReaderDrawerActivity::r3Enabled() { return r3Mode && OrbitInkUi::chromeApplies(); }

int EpubReaderDrawerActivity::r3PanelTop() const { return renderer.getScreenHeight() - r3(768) + r3(kPanelRef); }

// Every other action stays reachable: Annotations and Bookmarks open their empty states when
// the book has none yet, and Dictionary without a dictionary opens the book's dictionary choice.
// The light needs a frontlight (beta4.json: an absent icon reserves no action, the others
// keep their places).
bool EpubReaderDrawerActivity::r3ActionAvailable(const R3Action action) const {
  return action != R3Action::Light || Frontlight.present();
}

void EpubReaderDrawerActivity::showR3Panel(const bool shown) {
  r3PanelShown = shown;
  if (shown) r3PaneFromPanel = false;
  r3TextShown = false;
  state.pane = ReaderDrawerPane::Root;
  state.selectedIndex = 0;
  state.paneTopIndex = 0;
  // The panel and the tabbed sheet differ in height: repaint the page the taller one hid.
  activityManager.restoreBackdropBehindCurrentOverlay();
  requestUpdate();
}

void EpubReaderDrawerActivity::activateR3(const R3Action action) {
  if (!r3ActionAvailable(action)) return;
  switch (action) {
    case R3Action::Chapters:
      activateRow(RowId::SelectChapter);
      return;
    case R3Action::Text:
      showR3Text();
      return;
    case R3Action::Bookmarks:
      activateRow(RowId::ViewBookmarks);
      return;
    case R3Action::Annotations:
      activateRow(RowId::ViewClippings);
      return;
    case R3Action::Dictionary:
      if (hasDictionary) {
        activateRow(RowId::Lookup);
      } else {
        closeAndReturn(false, EpubReaderMenuAction::SET_BOOK_DICTIONARY, true);
      }
      return;
    case R3Action::GoTo:
      showR3Panel(false);
      r3PaneFromPanel = true;
      activateRow(RowId::GoToPercent);
      return;
    case R3Action::SwitchBook:
      closeAndReturn(false, EpubReaderMenuAction::SWITCH_BOOK, false);
      return;
    case R3Action::Quit:
      closeAndReturn(false, EpubReaderMenuAction::GO_HOME, false);
      return;
    case R3Action::Sync:
      // BookOrbit when it is set up (or nothing is: its settings open), else KOReader Sync.
      closeAndReturn(false,
                     BOOKORBIT_STORE.hasCredentials() || !KOREADER_STORE.hasCredentials()
                         ? EpubReaderMenuAction::BOOKORBIT_SYNC
                         : EpubReaderMenuAction::SYNC,
                     false);
      return;
    case R3Action::Light:
      closeAndReturn(false, EpubReaderMenuAction::OPEN_LIGHT_PANEL, false);
      return;
    case R3Action::More:
      showR3Panel(false);
      changeTab(ReaderDrawerTab::More);
      return;
    case R3Action::Close:
    case R3Action::Count:
      closeAndReturn(true);
      return;
  }
}

void EpubReaderDrawerActivity::onR3Event(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<EpubReaderDrawerActivity*>(user);
  self->app.clearTapFlash();
  if (event.value == kR3TextBase - 1) {
    self->r3TextShown = false;
    self->showR3Panel(true);
    return;
  }
  if (event.value >= kR3TextBase) {
    const int index = event.value - kR3TextBase;
    if (index / 4 >= kR3TextRowCount) return;
    self->onR3TextControl(static_cast<R3TextRow>(index / 4), static_cast<R3TextControl>(index % 4));
    return;
  }
  if (event.value < 0 || event.value >= static_cast<int16_t>(R3Action::Count)) return;
  self->activateR3(static_cast<R3Action>(event.value));
}

bool EpubReaderDrawerActivity::handleR3ButtonInput() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    closeAndReturn(true);
    return true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (r3Focus >= 0 && r3Focus < kR3OrderCount) activateR3(kR3Order[r3Focus]);
    return true;
  }
  bool moved = false;
  buttonNavigator.onNextRelease([&] {
    int next = r3Focus;
    for (int i = 0; i < kR3OrderCount; i++) {
      next = (next + 1) % kR3OrderCount;
      if (r3ActionAvailable(kR3Order[next])) break;
    }
    r3Focus = static_cast<int8_t>(next);
    moved = true;
  });
  buttonNavigator.onPreviousRelease([&] {
    int next = r3Focus < 0 ? 0 : r3Focus;
    for (int i = 0; i < kR3OrderCount; i++) {
      next = (next + kR3OrderCount - 1) % kR3OrderCount;
      if (r3ActionAvailable(kR3Order[next])) break;
    }
    r3Focus = static_cast<int8_t>(next);
    moved = true;
  });
  if (moved) requestUpdate();
  return moved;
}

void EpubReaderDrawerActivity::buildR3Panel(UiApp::ScreenType& screen) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int top = r3PanelTop();
  // Reference y to this screen: the sheet keeps its reference height above the foot.
  const int shift = top - r3(kPanelRef);
  const auto at = [shift](const int x, const int y, const int w, const int h) {
    return Rect{r3(x), shift + r3(y), r3Span(x, w), r3Span(y, h)};
  };
  drawerHandleRect = {};
  const auto focused = [this](const R3Action action) { return r3Focus >= 0 && kR3Order[r3Focus] == action; };
  const auto hit = [&screen](const Rect& rect, const R3Action action) {
    screen.frame().hit(toUi(rect), ACTION_R3, static_cast<int16_t>(action), fui::InputTouch);
  };

  // The page above stays visible; a tap on it closes the menu.
  screen.frame().hit(fui::Rect{0, 0, static_cast<int16_t>(width), static_cast<int16_t>(top)}, ACTION_DISMISS, 0,
                     fui::InputTouch);
  renderer.fillRect(0, top, width, height - top, false);
  renderer.fillRect(0, top, width, 1);

  // The book and where in it: "Chapter VII · 42 %".
  const std::string title = epub ? epub->getTitle() : std::string{};
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, at(24, 344, 276, 32), shift + r3(366), title.c_str(),
                       OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  char percentText[16];
  snprintf(percentText, sizeof(percentText), tr(STR_MENU_PERCENT_FORMAT), percent / 100);  // hundredths
  std::string where = chapterTitle;
  if (!where.empty()) where += " · ";
  where += percentText;
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, at(24, 378, 276, 28), shift + r3(397), where.c_str());

  // Sync, light, more, close: a light-less reader leaves its place empty.
  struct TopIcon {
    R3Action action;
    const freeink::Icon& icon;
  };
  const TopIcon icons[] = {{R3Action::Sync, ORBITINK_ICON(sync)},
                           {R3Action::Light, ORBITINK_ICON(light)},
                           {R3Action::More, ORBITINK_ICON(more)},
                           {R3Action::Close, ORBITINK_ICON(close)}};
  for (int i = 0; i < 4; i++) {
    if (!r3ActionAvailable(icons[i].action)) continue;
    const Rect box = at(kTopIconX[i], 337, 54, 64);
    drawLucideIcon(renderer, icons[i].icon, box.x + (box.width - icons[i].icon.w) / 2,
                   box.y + (box.height - icons[i].icon.h) / 2);
    hit(box, icons[i].action);
    if (focused(icons[i].action)) OrbitInkUi::drawFocus(renderer, box);
  }

  // Six secondary actions, two columns.
  struct Item {
    R3Action action;
    StrId label;
    const freeink::Icon& icon;
  };
  const Item items[] = {
      {R3Action::Chapters, StrId::STR_MENU_CONTENTS, ORBITINK_ICON(chapters)},
      {R3Action::Text, StrId::STR_MENU_TEXT, ORBITINK_ICON(font)},
      {R3Action::Bookmarks, StrId::STR_BOOKMARKS, ORBITINK_ICON(bookmark)},
      {R3Action::Annotations, StrId::STR_ANNOTATIONS, ORBITINK_ICON(annotations)},
      {R3Action::Dictionary, StrId::STR_READER_PANEL_DICTIONARY, ORBITINK_ICON(dictionary)},
      {R3Action::GoTo, StrId::STR_MENU_GO_TO, ORBITINK_ICON(go_to)},
  };
  for (int i = 0; i < 6; i++) {
    const Rect cell = at(i % 2 == 0 ? 24 : kSecondColumnX, kGridTop + (i / 2) * kGridStep, kColumnW, kGridButtonH);
#if ORBITINK_UI_DENSITY_HIGH
    // The Metalio lists them as rows: the icon and the label at the left, a rule under them.
    if (focused(items[i].action)) OrbitInkUi::drawFocus(renderer, cell);
    drawLucideIcon(renderer, items[i].icon, cell.x, cell.y + (cell.height - items[i].icon.h) / 2);
    const int labelX = cell.x + items[i].icon.w + r3(12);
    OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{labelX, cell.y, cell.x + cell.width - labelX, cell.height},
                         cell.y + cell.height / 2 + renderer.getFontAscenderSize(UI_10_FONT_ID) * 2 / 5,
                         I18N.get(items[i].label), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    OrbitInkUi::drawRule(renderer, cell.x, cell.y + cell.height, cell.width);
#else
    OrbitInkUi::drawButton(renderer, cell, I18N.get(items[i].label), false, focused(items[i].action), &items[i].icon);
#endif
    hit(cell, items[i].action);
  }

  // Switch book, then Exit book (a text button).
  const Rect switchBook = at(24, 627, 504, 64);
  OrbitInkUi::drawButton(renderer, switchBook, tr(STR_MENU_SWITCH_BOOK), true, focused(R3Action::SwitchBook),
                         &ORBITINK_ICON(switch_book));
  hit(switchBook, R3Action::SwitchBook);
  const Rect exitBook = at(24, 703, 504, 52);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, exitBook, shift + r3(739), tr(STR_MENU_EXIT_BOOK),
                       OrbitInkUi::Align::Center, EpdFontFamily::BOLD);
  if (focused(R3Action::Quit)) OrbitInkUi::drawFocus(renderer, exitBook);
  hit(exitBook, R3Action::Quit);
  (void)height;
}

// ---- The Text pane (beta.4 "Typographie" mockup) ----
// A4 reference px: the bar over the page (0-100, "Texte" in the serif), the live page under
// it, then rows of 54 (size, line spacing, side margins, text darkness, the typeface weight
// for a scalable font, font, justification) with outlined step buttons, and a last row with
// Text options (every other setting) beside Done.
namespace {
constexpr int kTextRow = 54;
constexpr int kTextStepWidth = 54;
constexpr int kTextStepHeight = 46;
constexpr int kTextDoneRow = 64;
constexpr int kTextDoneHeight = 56;
constexpr int kTextOptionsWidth = 301;
constexpr int kTextFoot = 12;
constexpr int kTextLineStep = 10;  // line spacing moves by 0.1
}  // namespace

int EpubReaderDrawerActivity::r3TextRows(R3TextRow* rows) const {
  int count = 0;
  rows[count++] = R3TextRow::Size;
  rows[count++] = R3TextRow::Line;
  rows[count++] = R3TextRow::Margins;
  rows[count++] = R3TextRow::Darkness;
  if (sdFontSystem.isScalableFamily(draft.sdFontFamilyName.data())) rows[count++] = R3TextRow::Weight;
  rows[count++] = R3TextRow::Font;
  rows[count++] = R3TextRow::Justify;
  rows[count++] = R3TextRow::Done;
  return count;
}

// Text darkness maps the grey levels of anti-aliased glyphs (GlyphBitmap planeLevels): with
// anti-aliasing off the page is pure black and white and the setting changes nothing.
bool EpubReaderDrawerActivity::r3TextRowActive(const R3TextRow row) const {
  return row != R3TextRow::Darkness || draft.textAntiAliasing != 0;
}

void EpubReaderDrawerActivity::loadR3TextWeightProfile() {
  if (!sdFontSystem.isScalableFamily(draft.sdFontFamilyName.data())) return;
  ttfRenderProfile = TTF_RENDER_PROFILES.profileFor(draft.sdFontFamilyName.data());
  initialTtfRenderProfile = ttfRenderProfile;
  ttfRenderingChanged = false;
}

int EpubReaderDrawerActivity::r3TextTop() const {
  R3TextRow rows[kR3TextRowCount];
  const int count = r3TextRows(rows);
  return renderer.getScreenHeight() - r3((count - 1) * kTextRow + kTextDoneRow + kTextFoot);
}

void EpubReaderDrawerActivity::showR3Text() {
  r3PanelShown = false;
  r3TextShown = true;
  r3TextEditing = false;
  r3TextFocus = r3Focus >= 0 ? 0 : -1;  // keep button focus when it came by buttons
  state.pane = ReaderDrawerPane::Root;
  loadR3TextWeightProfile();
  activityManager.restoreBackdropBehindCurrentOverlay();
  requestUpdate();
}

const char* EpubReaderDrawerActivity::r3TextValue(const R3TextRow row, char* buffer, const size_t size) const {
  switch (row) {
    case R3TextRow::Size:
      snprintf(buffer, size, "%u", static_cast<unsigned>(draft.readerFontPointSize));
      return buffer;
    case R3TextRow::Line: {
      // 140 % reads 1,4 in French and 1.4 in English; 135 % keeps its second decimal.
      const unsigned value = draft.lineHeightPercent;
      if (value % 10 == 0) {
        snprintf(buffer, size, "%u%s%u", value / 100, tr(STR_DECIMAL_SEPARATOR), (value / 10) % 10);
      } else {
        snprintf(buffer, size, "%u%s%02u", value / 100, tr(STR_DECIMAL_SEPARATOR), value % 100);
      }
      return buffer;
    }
    case R3TextRow::Margins:
      snprintf(buffer, size, "%u", static_cast<unsigned>(draft.screenMarginHorizontal));
      return buffer;
    case R3TextRow::Darkness:
      if (!r3TextRowActive(row)) return tr(STR_TEXT_DARKNESS_NEEDS_AA);
      return rowValue(RowId::TextDarkness, buffer, size);
    case R3TextRow::Weight:
      return TtfRenderOptionsActivity::rowValue(TtfRenderOptionsActivity::Row::Weight, ttfRenderProfile);
    case R3TextRow::Font:
      return rowValue(RowId::FontFamily, buffer, size);
    case R3TextRow::Justify:
    case R3TextRow::Done:
    case R3TextRow::Count:
      break;
  }
  buffer[0] = '\0';
  return buffer;
}

void EpubReaderDrawerActivity::stepR3Text(const R3TextRow row, const int direction) {
  switch (row) {
    case R3TextRow::Size: {
      // The sizes the chosen font offers (every step for scalable and built-in fonts).
      std::vector<uint8_t> sizes;
      if (draft.sdFontFamilyName[0] != '\0') {
        sdFontSystem.refreshIfDirty();
        if (const auto* family = sdFontSystem.registry().findFamily(draft.sdFontFamilyName.data()))
          sizes = family->availableSizes();
      }
      if (sizes.empty()) sizes.assign(std::begin(BUILTIN_READER_FONT_SIZES), std::end(BUILTIN_READER_FONT_SIZES));
      int index = 0;
      while (index + 1 < static_cast<int>(sizes.size()) &&
             sizes[static_cast<size_t>(index)] < draft.readerFontPointSize)
        index++;
      // On a size between two steps, the first press lands on the nearest step that way.
      if (direction < 0 && sizes[static_cast<size_t>(index)] >= draft.readerFontPointSize) index--;
      if (direction > 0 && sizes[static_cast<size_t>(index)] <= draft.readerFontPointSize) index++;
      if (index < 0 || index >= static_cast<int>(sizes.size())) return;
      fontPreviewLoading = ReaderUtils::shouldShowFontPreviewLoading(draft.sdFontFamilyName.data());
      draft.readerFontPointSize = sizes[static_cast<size_t>(index)];
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::Relayout);
      break;
    }
    case R3TextRow::Line: {
      const int stepped = (draft.lineHeightPercent + direction * kTextLineStep) / kTextLineStep * kTextLineStep;
      const uint8_t value = CrossPointSettings::clampedLineHeightPercent(static_cast<uint8_t>(std::clamp<int>(
          stepped, CrossPointSettings::MIN_LINE_HEIGHT_PERCENT, CrossPointSettings::MAX_LINE_HEIGHT_PERCENT)));
      if (value == draft.lineHeightPercent) return;
      draft.lineHeightPercent = value;
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::Relayout);
      break;
    }
    case R3TextRow::Margins: {
      const uint8_t value = static_cast<uint8_t>(
          std::clamp<int>(draft.screenMarginHorizontal + direction * 4,  // side margins only
                          CrossPointSettings::MIN_SCREEN_MARGIN, CrossPointSettings::MAX_SCREEN_MARGIN));
      if (value == draft.screenMarginHorizontal) return;
      draft.screenMarginHorizontal = value;
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::Relayout);
      break;
    }
    case R3TextRow::Weight: {
      // The scalable font's own weight (its rendering profile, as in "…" > font > rendering).
      using TtfRow = TtfRenderOptionsActivity::Row;
      const auto* options = TtfRenderOptionsActivity::optionLabels(TtfRow::Weight);
      if (!options || options->empty()) return;
      const int value = std::clamp<int>(ttfRenderProfile.weight + direction, 0, static_cast<int>(options->size()) - 1);
      if (value == ttfRenderProfile.weight) return;
      TtfRenderOptionsActivity::setOption(ttfRenderProfile, TtfRow::Weight, value);
      saveTtfRenderingProfile();
      finishTtfRenderingEdit();  // reloads the family so the page below shows the new weight
      break;
    }
    case R3TextRow::Darkness: {
      if (!r3TextRowActive(row)) return;
      // Normal, dark, darker.
      const int value = std::clamp<int>(draft.textDarkness + direction, 0, 2);
      if (value == draft.textDarkness) return;
      draft.textDarkness = static_cast<uint8_t>(value);
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::NonLayout);
      break;
    }
    case R3TextRow::Font: {
      if (fontSettingIndexes.empty()) discoverFonts();
      if (fontSettingIndexes.empty()) return;
      const int count = static_cast<int>(fontSettingIndexes.size());
      const int current = currentFontSelectionIndex();
      const int next = ((current < 0 ? 0 : current) + direction + count) % count;
      if (next == current) return;
      fontPreviewLoading = true;
      const uint8_t settingIndex = fontSettingIndexes[static_cast<size_t>(next)];
      if (settingIndex < CrossPointSettings::BUILTIN_FONT_COUNT) {
        draft.fontFamily = settingIndex;
        draft.sdFontFamilyName[0] = '\0';
      } else {
        const auto& families = sdFontSystem.registry().getFamilies();
        const size_t familyIndex = settingIndex - CrossPointSettings::BUILTIN_FONT_COUNT;
        if (familyIndex >= families.size()) return;
        std::strncpy(draft.sdFontFamilyName.data(), families[familyIndex].name.c_str(),
                     draft.sdFontFamilyName.size() - 1);
        draft.sdFontFamilyName.back() = '\0';
      }
      loadR3TextWeightProfile();
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::Relayout);
      break;
    }
    case R3TextRow::Justify:
      // On: justified. Off: aligned left (also the way out of centred, right or the book's style).
      draft.paragraphAlignment = draft.paragraphAlignment == 0 ? 1 : 0;
      markSettingChanged(ReaderSettingsChangeMask::Preview | ReaderSettingsChangeMask::Relayout);
      break;
    case R3TextRow::Done:
    case R3TextRow::Count:
      return;
  }
  requestUpdate();
}

void EpubReaderDrawerActivity::onR3TextControl(const R3TextRow row, const R3TextControl control) {
  if (row == R3TextRow::Done && control == R3TextControl::Minus) {
    showR3Panel(false);
    changeTab(ReaderDrawerTab::Font);
    return;
  }
  if (row == R3TextRow::Done) {
    closeAndReturn(true);  // the drawer commits the draft whichever way it closes
    return;
  }
  if (row == R3TextRow::Justify) {
    stepR3Text(row, 1);
    return;
  }
  stepR3Text(row, control == R3TextControl::Minus ? -1 : 1);
}

bool EpubReaderDrawerActivity::handleR3TextButtonInput() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (r3TextEditing) {
      r3TextEditing = false;
      requestUpdate();
      return true;
    }
    r3TextShown = false;
    showR3Panel(true);
    return true;
  }
  R3TextRow rows[kR3TextRowCount];
  const int rowCount = r3TextRows(rows);
  if (r3TextFocus >= rowCount) r3TextFocus = static_cast<int8_t>(rowCount - 1);
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (r3TextFocus < 0) {
      r3TextFocus = 0;
    } else {
      const auto row = rows[r3TextFocus];
      if (row == R3TextRow::Done || row == R3TextRow::Justify) {
        onR3TextControl(row, R3TextControl::Tap);
        return true;
      }
      r3TextEditing = !r3TextEditing;
    }
    requestUpdate();
    return true;
  }
  bool handled = false;
  buttonNavigator.onNextRelease([&] {
    if (r3TextEditing) {
      stepR3Text(rows[r3TextFocus], 1);
    } else {
      r3TextFocus = static_cast<int8_t>((r3TextFocus + 1) % rowCount);
      requestUpdate();
    }
    handled = true;
  });
  buttonNavigator.onPreviousRelease([&] {
    if (r3TextEditing) {
      stepR3Text(rows[r3TextFocus], -1);
    } else {
      r3TextFocus = static_cast<int8_t>(r3TextFocus <= 0 ? rowCount - 1 : r3TextFocus - 1);
      requestUpdate();
    }
    handled = true;
  });
  return handled;
}

void EpubReaderDrawerActivity::buildR3TextPane(UiApp::ScreenType& screen) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int top = r3TextTop();
  const int barBottom = r3(kBarBottom);
  const int lineWidth = width - 2 * kMargin;
  const int rule = r3(1) > 1 ? 2 : 1;
  drawerHandleRect = {};
  const auto hit = [&screen](const Rect& rect, const R3TextRow row, const R3TextControl control) {
    screen.frame().hit(toUi(rect), ACTION_R3,
                       static_cast<int16_t>(kR3TextBase + static_cast<int>(row) * 4 + static_cast<int>(control)),
                       fui::InputTouch);
  };

  // The bar: back, then "Texte" in the serif, over the live page.
  renderer.fillRect(0, 0, width, barBottom, false);
  OrbitInkUi::drawStatusBand(renderer);
  const Rect back{0, kStatusBand, r3(76), barBottom - kStatusBand};
  const freeink::Icon& backIcon = ORBITINK_ICON(back);
  const int barMiddle = (kStatusBand + barBottom) / 2;
  drawLucideIcon(renderer, backIcon, kMargin, barMiddle - backIcon.h / 2);
  OrbitInkUi::drawText(renderer, SERIF_FONT_ID,
                       Rect{kMargin + backIcon.w + r3(20), kStatusBand, width - 2 * back.width, back.height},
                       barMiddle + renderer.getFontAscenderSize(SERIF_FONT_ID) * 2 / 5, tr(STR_MENU_TEXT),
                       OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  renderer.fillRect(kMargin, barBottom - rule, lineWidth, rule);
  // Back returns to the reading panel (onR3Event).
  screen.frame().hit(toUi(back), ACTION_R3, static_cast<int16_t>(kR3TextBase - 1), fui::InputTouch);
  screen.frame().hit(
      fui::Rect{0, static_cast<int16_t>(barBottom), static_cast<int16_t>(width), static_cast<int16_t>(top - barBottom)},
      ACTION_DISMISS, 0, fui::InputTouch);

  renderer.fillRect(0, top, width, height - top, false);
  renderer.fillRect(0, top, width, rule);

  // Labels by R3TextRow.
  static constexpr StrId labels[] = {StrId::STR_TEXT_SIZE,     StrId::STR_TEXT_LINE_SPACING, StrId::STR_TEXT_MARGINS,
                                     StrId::STR_TEXT_DARKNESS, StrId::STR_TEXT_WEIGHT,       StrId::STR_TEXT_FONT,
                                     StrId::STR_TEXT_JUSTIFY};
  R3TextRow rows[kR3TextRowCount];
  const int rowCount = r3TextRows(rows);
  const int rowHeight = r3(kTextRow);
  const int ascender = renderer.getFontAscenderSize(UI_12_FONT_ID);
  // The controls' column: - at its left, the value in its middle, + at its right.
  const int controlsWidth = r3(272);
  const int controlsLeft = width - kMargin - controlsWidth;
  const int signSize = r3(16);
  const int signStroke = r3(2);
  char buffer[64];
  for (int i = 0; i < rowCount - 1; i++) {
    const auto row = rows[i];
    const int y = top + i * rowHeight;
    const int middle = y + rowHeight / 2;
    const int baseline = middle + ascender * 2 / 5;
    if (i > 0) renderer.fillRect(kMargin, y, lineWidth, 1);
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kMargin, y, controlsLeft - kMargin, rowHeight}, baseline,
                         I18N.get(labels[static_cast<int>(row)]));
    const int stepWidth = r3(kTextStepWidth);
    const int stepHeight = r3(kTextStepHeight);
    const Rect minus{controlsLeft, y, stepWidth, rowHeight};
    const Rect plus{width - kMargin - stepWidth, y, stepWidth, rowHeight};
    const Rect value{minus.x + minus.width, y, plus.x - minus.x - minus.width, rowHeight};
    if (row == R3TextRow::Justify) {
      // The switch: a black pill with a white knob at its right when on, an outline otherwise.
      const bool on = draft.paragraphAlignment == 0;
      const int pillWidth = r3(52);
      const int pillHeight = r3(28);
      const int pillX = width - kMargin - pillWidth;
      const int pillY = middle - pillHeight / 2;
      const int knob = pillHeight - 2 * r3(4);
      if (on) {
        renderer.fillRoundedRect(pillX, pillY, pillWidth, pillHeight, pillHeight / 2, Color::Black);
        renderer.fillRoundedRect(pillX + pillWidth - r3(4) - knob, pillY + r3(4), knob, knob, knob / 2, Color::White);
      } else {
        renderer.drawRoundedRect(pillX, pillY, pillWidth, pillHeight, 2, pillHeight / 2, true);
        renderer.fillRoundedRect(pillX + r3(4), pillY + r3(4), knob, knob, knob / 2, Color::Black);
      }
      hit(Rect{kMargin, y, lineWidth, rowHeight}, row, R3TextControl::Tap);
    } else if (!r3TextRowActive(row)) {
      // No effect in this mode: the reason in place of the value, and no controls.
      OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{controlsLeft, y, controlsWidth, rowHeight}, baseline,
                           r3TextValue(row, buffer, sizeof(buffer)), OrbitInkUi::Align::End);
    } else {
      OrbitInkUi::drawCard(renderer, Rect{minus.x, middle - stepHeight / 2, stepWidth, stepHeight});
      OrbitInkUi::drawCard(renderer, Rect{plus.x, middle - stepHeight / 2, stepWidth, stepHeight});
      if (row == R3TextRow::Size || row == R3TextRow::Line || row == R3TextRow::Margins) {
        renderer.fillRect(minus.x + (minus.width - signSize) / 2, middle - signStroke / 2, signSize, signStroke);
        renderer.fillRect(plus.x + (plus.width - signSize) / 2, middle - signStroke / 2, signSize, signStroke);
        renderer.fillRect(plus.x + (plus.width - signStroke) / 2, middle - signSize / 2, signStroke, signSize);
      } else {
        const freeink::Icon& left = ORBITINK_ICON(chevron_left);
        const freeink::Icon& right = ORBITINK_ICON(chevron_right);
        drawLucideIcon(renderer, left, minus.x + (minus.width - left.w) / 2, middle - left.h / 2);
        drawLucideIcon(renderer, right, plus.x + (plus.width - right.w) / 2, middle - right.h / 2);
      }
      OrbitInkUi::drawText(renderer, UI_12_FONT_ID, value, baseline, r3TextValue(row, buffer, sizeof(buffer)),
                           OrbitInkUi::Align::Center);
      hit(minus, row, R3TextControl::Minus);
      hit(plus, row, R3TextControl::Plus);
    }
    if (r3TextFocus == i) {
      const Rect ring = r3TextEditing ? value : Rect{kMargin, y, lineWidth, rowHeight};
      renderer.drawRoundedRect(ring.x + 2, ring.y + 2, ring.width - 4, ring.height - 4, r3TextEditing ? 2 : 3,
                               kButtonRadius, true);
    }
  }

  // Text options opens the tabs with every other text setting; Done closes the drawer.
  const int doneTop = top + (rowCount - 1) * rowHeight;
  renderer.fillRect(kMargin, doneTop, lineWidth, rule);
  const int doneY = doneTop + r3(kTextDoneRow - kTextDoneHeight);
  const Rect options{kMargin, doneY, r3Span(24, kTextOptionsWidth), r3(kTextDoneHeight)};
  const int doneX = options.x + options.width + r3(8);
  const Rect done{doneX, doneY, width - kMargin - doneX, options.height};
  OrbitInkUi::drawButton(renderer, options, tr(STR_TEXT_OPTIONS), false);
  hit(options, R3TextRow::Done, R3TextControl::Minus);
  OrbitInkUi::drawButton(renderer, done, tr(STR_TEXT_DONE), true, r3TextFocus == rowCount - 1);
  hit(done, R3TextRow::Done, R3TextControl::Tap);
}
