// The reading menu (interface v10): a sheet at the page's foot, and the Text page behind its
// "Text" action. "More actions" is in EpubReaderDrawerMenu.cpp.
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <OrbitInkHalFrontlight.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <limits>

#include "BookOrbitCredentialStore.h"
#include "EpubReaderDrawerActivity.h"
#include "MappedInputManager.h"
#include "ReaderFontLoading.h"
#include "ReaderFontSizeStep.h"
#include "ReaderUtils.h"
#include "SdCardFontSystem.h"
#include "TtfRenderProfileStore.h"
#include "activities/ActivityManager.h"
#include "activities/settings/TtfRenderOptionsActivity.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace fui = freeink::ui;
using namespace OrbitInkTokens;

namespace {
// v10 `menu`, native pixels of each reader: the sheet's top, then "Reading", the place in the
// book, two columns of actions, Switch book and Exit book. The page stays visible above.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kSheetHeight = 636;
constexpr int kTitleBaselineY = 650;
constexpr int kMetaBaselineY = 701;
constexpr int kGridTop = 726;
constexpr int kGridStep = 76;
constexpr int kGridButtonH = 76;
constexpr int kColumnW = 288;
constexpr int kSecondColumnX = 355;
#else
constexpr int kSheetHeight = 410;
constexpr int kTitleBaselineY = 400;
constexpr int kMetaBaselineY = 428;
constexpr int kTopIconX[] = {352, 396, 441, 485};  // 44 px boxes, the icon in the middle
constexpr int kGridTop = 445;
constexpr int kGridStep = 67;
constexpr int kGridButtonH = 59;
constexpr int kColumnW = 248;
constexpr int kSecondColumnX = 280;
#endif

fui::Rect toUi(const Rect& rect) {
  return fui::Rect{static_cast<int16_t>(rect.x), static_cast<int16_t>(rect.y), static_cast<int16_t>(rect.width),
                   static_cast<int16_t>(rect.height)};
}
}  // namespace

bool EpubReaderDrawerActivity::r3Enabled() { return r3Mode && OrbitInkUi::chromeApplies(); }

int EpubReaderDrawerActivity::r3PanelTop() const { return renderer.getScreenHeight() - kSheetHeight; }

// Every other action stays reachable: Annotations and Bookmarks open their empty states when
// the book has none yet, and Dictionary without a dictionary opens the book's dictionary choice.
// The light needs a frontlight (beta4.json: an absent icon reserves no action, the others
// keep their places).
bool EpubReaderDrawerActivity::r3ActionAvailable(const R3Action action) const {
  return action != R3Action::Light || Frontlight.present();
}

void EpubReaderDrawerActivity::showR3Panel(const bool shown) {
  r3PanelShown = shown;
  if (shown) {
    r3PaneFromPanel = false;
    state.menuPage = ReaderMenuPage::None;
  }
  r3TextShown = false;
  state.pane = ReaderDrawerPane::Root;
  state.selectedIndex = 0;
  state.paneTopIndex = 0;
  // The panel is shorter than what it replaces: repaint the page the taller one hid.
  previousDrawerEdge = -1;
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
      if (menuPagesApply()) {
        showR3Text();
      } else {
        showR3Panel(false);
        changeTab(ReaderDrawerTab::Font);
      }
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
      closeAndReturn(false, EpubReaderMenuAction::BOOKORBIT_SYNC, false);
      return;
    case R3Action::Light:
      closeAndReturn(false, EpubReaderMenuAction::OPEN_LIGHT_PANEL, false);
      return;
    case R3Action::More:
      if (menuPagesApply()) {
        buttonFocusActive = r3Focus >= 0;
        openMenuPage(ReaderMenuPage::More);
        return;
      }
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
    self->showR3Panel(true);
    return;
  }
  self->r3Focus = -1;
  self->r3TextFocus = -1;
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
  // The layout's y (portrait) to this screen: the sheet keeps its place above the foot.
#if ORBITINK_UI_DENSITY_HIGH
  const int shift = height - 1216;
#else
  const int shift = height - 768;
#endif
  const auto at = [shift](const int x, const int y, const int w, const int h) { return Rect{x, shift + y, w, h}; };
  drawerHandleRect = {};
  const auto focused = [this](const R3Action action) { return r3Focus >= 0 && kR3Order[r3Focus] == action; };
  const auto hit = [&screen](const Rect& rect, const R3Action action) {
    screen.frame().hit(toUi(rect), ACTION_R3, static_cast<int16_t>(action), fui::InputTouch);
  };

  // The page above stays visible; a tap on it closes the menu.
  screen.frame().hit(fui::Rect{0, 0, static_cast<int16_t>(width), static_cast<int16_t>(top)}, ACTION_DISMISS, 0,
                     fui::InputTouch);
  renderer.fillRect(0, top, width, height - top, false);
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::fadeSurface(renderer, Rect{0, top, width, height - top}, 180, kSurfaceLight, 0, 64);
  renderer.fillRect(0, top, width, 1);
#else
  renderer.fillRect(0, top, width, 2);
#endif

  // Where in the book: "VII. The tide · 39 %".
  char percentText[16];
  snprintf(percentText, sizeof(percentText), tr(STR_MENU_PERCENT_FORMAT), percent / 100);  // hundredths
  std::string where = chapterTitle;
  if (!where.empty()) where += " · ";
  where += percentText;
  const int contentWidth = r3(552) - 2 * kMargin;
  const auto iconButton = [&](const Rect& box, const freeink::Icon& icon, const R3Action action) {
    if (!r3ActionAvailable(action)) return;
    drawLucideIcon(renderer, icon, box.x + (box.width - icon.w) / 2, box.y + (box.height - icon.h) / 2);
    hit(box, action);
    if (focused(action)) OrbitInkUi::drawFocus(renderer, box);
  };
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawText(renderer, OrbitInkType::sectionTitle(), at(kMargin, 610, contentWidth - 80, 60),
                       shift + kTitleBaselineY, tr(STR_READER_MENU_TITLE));
  OrbitInkUi::drawText(renderer, OrbitInkType::meta(), at(kMargin, 676, contentWidth, 34), shift + kMetaBaselineY,
                       where.c_str());
  iconButton(at(568, 603, 80, 80), ORBITINK_ICON(close), R3Action::Close);
#else
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, at(kMargin, 372, 320, 36), shift + kTitleBaselineY,
                       tr(STR_READER_MENU_TITLE), OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, at(kMargin, 410, contentWidth, 26), shift + kMetaBaselineY,
                       where.c_str());
  iconButton(at(kTopIconX[0], 364, 44, 54), ORBITINK_ICON(sync), R3Action::Sync);
  iconButton(at(kTopIconX[1], 364, 44, 54), ORBITINK_ICON(light), R3Action::Light);
  iconButton(at(kTopIconX[2], 364, 44, 54), ORBITINK_ICON(more), R3Action::More);
  iconButton(at(kTopIconX[3], 364, 44, 54), ORBITINK_ICON(close), R3Action::Close);
#endif

  // The secondary actions in two columns: buttons on the A4, ruled rows on the Metalio, which
  // has the height for the light and the sync among them.
  struct Item {
    R3Action action;
    StrId label;
    const freeink::Icon& icon;
  };
  const Item items[] = {
      {R3Action::Chapters, StrId::STR_MENU_CONTENTS, ORBITINK_SMALL_ICON(chapters)},
      {R3Action::Text, StrId::STR_MENU_TEXT, ORBITINK_SMALL_ICON(font)},
      {R3Action::Bookmarks, StrId::STR_BOOKMARKS, ORBITINK_SMALL_ICON(bookmark)},
      {R3Action::Annotations, StrId::STR_ANNOTATIONS, ORBITINK_SMALL_ICON(annotations)},
      {R3Action::Dictionary, StrId::STR_READER_PANEL_DICTIONARY, ORBITINK_SMALL_ICON(dictionary)},
#if ORBITINK_UI_DENSITY_HIGH
      {R3Action::Light, StrId::STR_FRONTLIGHT, ORBITINK_SMALL_ICON(light)},
      {R3Action::Sync, StrId::STR_SYNC, ORBITINK_SMALL_ICON(sync)},
#endif
      {R3Action::GoTo, StrId::STR_MENU_GO_TO, ORBITINK_SMALL_ICON(go_to)},
  };
  int cellIndex = 0;
  for (const Item& item : items) {
    if (!r3ActionAvailable(item.action)) continue;  // no frontlight: the others close the gap
    const Rect cell = at(cellIndex % 2 == 0 ? kMargin : kSecondColumnX, kGridTop + (cellIndex / 2) * kGridStep,
                         kColumnW, kGridButtonH);
    ++cellIndex;
#if ORBITINK_UI_DENSITY_HIGH
    if (focused(item.action)) OrbitInkUi::drawFocus(renderer, cell);
    drawLucideIcon(renderer, item.icon, cell.x, cell.y + (cell.height - item.icon.h) / 2);
    constexpr int kIconGap = 14;
    const int labelX = cell.x + item.icon.w + kIconGap;
    const int font = uiFont(UiFace::Sans530, 27);
    OrbitInkUi::drawText(renderer, font, Rect{labelX, cell.y, cell.x + cell.width - labelX, cell.height},
                         OrbitInkUi::middleBaseline(renderer, font, cell.y, cell.height - kRule), I18N.get(item.label));
    OrbitInkUi::drawRule(renderer, cell.x, cell.y + cell.height - 1, cell.width);
#else
    OrbitInkUi::drawButton(renderer, cell, I18N.get(item.label), false, focused(item.action), &item.icon);
#endif
    hit(cell, item.action);
  }

#if ORBITINK_UI_DENSITY_HIGH
  const auto link = [&](const Rect& box, const char* label, const R3Action action, const bool arrow) {
    const int font = OrbitInkType::link();
    const int baseline = OrbitInkUi::middleBaseline(renderer, font, box.y, box.height);
    if (arrow) {
      OrbitInkUi::drawArrowLink(renderer, font, box, baseline, label);
    } else {
      OrbitInkUi::drawText(renderer, font, box, baseline, label, OrbitInkUi::Align::End);
    }
    if (focused(action)) OrbitInkUi::drawFocus(renderer, box);
    hit(box, action);
  };
  link(at(kMargin, 1048, 290, 76), tr(STR_READER_MORE_ACTIONS), R3Action::More, true);
  const Rect switchBook = at(353, 1048, 289, 76);
  link(at(353, 1127, 289, 60), tr(STR_READER_CLOSE_BOOK), R3Action::Quit, false);
  // A shorter main action than the others: the quiet label size on the solid box.
  renderer.fillRoundedRect(switchBook.x, switchBook.y, switchBook.width, switchBook.height, kButtonRadius,
                           Color::Black);
  OrbitInkUi::drawButtonFace(renderer, switchBook, tr(STR_MENU_SWITCH_BOOK), &ORBITINK_SMALL_ICON(switch_book), true,
                             false, OrbitInkType::actionOutline());
  if (focused(R3Action::SwitchBook)) OrbitInkUi::drawFocus(renderer, switchBook, true);
#else
  const Rect switchBook = at(kMargin, 652, contentWidth, 59);
  const Rect exitBook = at(150, 713, 252, 48);
  OrbitInkUi::drawText(renderer, SMALL_FONT_ID, exitBook, shift + 742, tr(STR_MENU_EXIT_BOOK),
                       OrbitInkUi::Align::Center, EpdFontFamily::BOLD);
  if (focused(R3Action::Quit)) OrbitInkUi::drawFocus(renderer, exitBook);
  hit(exitBook, R3Action::Quit);
  OrbitInkUi::drawButton(renderer, switchBook, tr(STR_MENU_SWITCH_BOOK), true, focused(R3Action::SwitchBook),
                         &ORBITINK_SMALL_ICON(switch_book), true);
#endif
  hit(switchBook, R3Action::SwitchBook);
}

// ---- The Text page (interface v10) ----
// Native pixels of each reader: the specimen, five lines with step buttons, the font and the
// justification, then Text options beside Done.
namespace {
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kSpecimenTop = 215;
constexpr int kSpecimenBottom = 353;
constexpr int kSpecimenBand = 164;  // its upper rule, over the "Preview" kicker
constexpr int kLinesTop = 370;
constexpr int kLineHeight = 77;
constexpr int kStepWidth = 62;
constexpr int kStepHeight = 57;
constexpr int kStepTop = 9;
constexpr int kStepSpace = 7;  // a value to its step buttons

constexpr int kChoicesTop = 755;
constexpr int kChoiceHeight = 72;
constexpr int kFootTop = 909;
constexpr int kFootHeight = 76;
constexpr int kDoneWidth = 162;
#else
constexpr int kSpecimenTop = 118;
constexpr int kSpecimenBottom = 201;
constexpr int kLinesTop = 206;
constexpr int kLineHeight = 60;
constexpr int kStepWidth = 54;
constexpr int kStepHeight = 56;
constexpr int kStepTop = 2;
constexpr int kStepSpace = 7;
constexpr int kChoicesTop = 506;
constexpr int kChoiceHeight = 58;
constexpr int kFootTop = 628;
constexpr int kFootHeight = 56;
constexpr int kDoneWidth = 194;
#endif
constexpr int kTextLineStep = 10;  // line spacing moves by 0.1
}  // namespace

Rect EpubReaderDrawerActivity::specimenRect(const GfxRenderer& renderer) {
  return Rect{0, kSpecimenTop, renderer.getScreenWidth(), kSpecimenBottom - kSpecimenTop};
}

Rect EpubReaderDrawerActivity::r3TextControlsRect(const GfxRenderer& renderer) {
  return Rect{0, kSpecimenBottom, renderer.getScreenWidth(), renderer.getScreenHeight() - kSpecimenBottom};
}

// What the preview draws from: the specimen on the Text page, the open page behind a sheet.
bool EpubReaderDrawerActivity::previewReady() const {
  return r3TextShown ? specimen && specimen->valid() : previewModel && previewModel->valid();
}

void EpubReaderDrawerActivity::renderSpecimen(const ReaderSettingsDraft& settings, const int fontId) {
  if (!specimen) return;
  const GfxRenderer::TextDarknessScope darkness(renderer, settings.textDarkness);
  const Rect area = specimenRect(renderer);
  int insets[4]{};
  renderer.getOrientedViewableTRBL(&insets[0], &insets[1], &insets[2], &insets[3]);
  // Under the page's title at least, wider with the book's margins.
  const int margin = std::max<int>(OrbitInkTokens::kMargin, settings.screenMarginHorizontal);
  const int left = std::max(margin, insets[3] + settings.screenMarginHorizontal);
  const int right = std::max(margin, insets[1] + settings.screenMarginHorizontal);
  const int width = std::max(1, area.width - right - left);
  // Whole lines only, unless even the first is taller than the box.
  const int bottom =
      renderer.getTextHeight(fontId) > area.height ? std::numeric_limits<int>::max() : area.y + area.height;
  renderer.beginTextClip(area.x, area.y, area.width, area.height);
  specimen->renderText(renderer, fontId, left, area.y, width, settings.lineHeightPercent, settings.wordSpacing,
                       settings.paragraphAlignment, settings.focusReadingEnabled, settings.guideReadingEnabled,
                       ReaderUtils::readerForegroundBlack(), bottom,
                       CrossPointSettings::characterSpacingLevel(settings.characterSpacing), settings.ruledLines);
  renderer.endTextClip();
}

// Text darkness maps the grey levels of anti-aliased glyphs (GlyphBitmap planeLevels): with
// anti-aliasing off the page is pure black and white and the setting changes nothing.
// The weight belongs to a scalable font's rendering: a built-in font has only its own.
bool EpubReaderDrawerActivity::r3TextRowActive(const R3TextRow row) const {
  if (row == R3TextRow::Darkness) return draft.textAntiAliasing != 0;
  if (row == R3TextRow::Weight) return sdFontSystem.isScalableFamily(draft.sdFontFamilyName.data());
  return true;
}

void EpubReaderDrawerActivity::loadR3TextWeightProfile() {
  if (!sdFontSystem.isScalableFamily(draft.sdFontFamilyName.data())) return;
  ttfRenderProfile = TTF_RENDER_PROFILES.profileFor(draft.sdFontFamilyName.data());
  initialTtfRenderProfile = ttfRenderProfile;
  ttfRenderingChanged = false;
}

void EpubReaderDrawerActivity::showR3Text() {
  if (!specimen) {
    specimen = makeUniqueNoThrow<SpecimenModel>();
    if (!specimen || !specimen->captureParagraph(tr(STR_TEXT_SPECIMEN))) {
      LOG_ERR("ERDM", "No specimen for the Text page");
      specimen.reset();
    }
  }
  {
    RenderLock lock(*this);
    const bool returning = state.menuPage == ReaderMenuPage::Text || state.menuPage == ReaderMenuPage::TextFont;
    r3PanelShown = false;
    r3TextShown = true;
    r3TextEditing = false;
    r3TextDrawn = false;
    r3TextFocusOnly = false;
    // The button focus stays on the row left for a list; from the panel, only when it came by buttons.
    if (!returning) r3TextFocus = r3Focus >= 0 ? 0 : -1;
    state.menuPage = ReaderMenuPage::Text;
    state.pane = ReaderDrawerPane::Root;
    paneRows.clear();
    menuRows.clear();
    loadR3TextWeightProfile();
  }
  requestUpdate();
}

const char* EpubReaderDrawerActivity::r3TextValue(const R3TextRow row, char* buffer, const size_t size) const {
  switch (row) {
    case R3TextRow::Size:
      snprintf(buffer, size, "%u pt", static_cast<unsigned>(draft.readerFontPointSize));
      return buffer;
    case R3TextRow::Line:
      snprintf(buffer, size, tr(STR_MENU_PERCENT_FORMAT), static_cast<int>(draft.lineHeightPercent));
      return buffer;
    case R3TextRow::Margins:
      snprintf(buffer, size, "%u px", static_cast<unsigned>(draft.screenMarginHorizontal));
      return buffer;
    case R3TextRow::Darkness:
      if (!r3TextRowActive(row)) return tr(STR_TEXT_DARKNESS_NEEDS_AA);
      return rowValue(RowId::TextDarkness, buffer, size);
    case R3TextRow::Weight:
      if (!r3TextRowActive(row)) return tr(STR_TEXT_WEIGHT_BY_FONT);
      return TtfRenderOptionsActivity::rowValue(TtfRenderOptionsActivity::Row::Weight, ttfRenderProfile);
    case R3TextRow::Font:
      return rowValue(RowId::FontFamily, buffer, size);
    case R3TextRow::Justify:
      return draft.paragraphAlignment == 0 ? tr(STR_TEXT_JUSTIFY_ON) : rowValue(RowId::Alignment, buffer, size);
    case R3TextRow::Options:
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
      if (!r3TextRowActive(row)) return;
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
    case R3TextRow::Font:
    case R3TextRow::Justify:
    case R3TextRow::Options:
    case R3TextRow::Done:
    case R3TextRow::Count:
      return;
  }
  requestUpdate();
}

void EpubReaderDrawerActivity::onR3TextControl(const R3TextRow row, const R3TextControl control) {
  switch (row) {
    case R3TextRow::Done:
      closeAndReturn(true);  // the drawer commits the draft whichever way it closes
      return;
    case R3TextRow::Options:
      buttonFocusActive = r3TextFocus >= 0;
      state.textOptionsFromText = true;
      openMenuPage(ReaderMenuPage::TextFont);
      return;
    case R3TextRow::Font:
    case R3TextRow::Justify:
      // Their lists take the whole page and come back here (menuPage is Text).
      buttonFocusActive = r3TextFocus >= 0;
      if (row == R3TextRow::Font) discoverFonts();
      {
        RenderLock lock(*this);
        r3TextShown = false;
      }
      if (row == R3TextRow::Font) {
        openPane(ReaderDrawerPane::FontFamily);
      } else {
        showEnumOptions(RowId::Alignment);
      }
      return;
    default:
      stepR3Text(row, control == R3TextControl::Minus ? -1 : 1);
      return;
  }
}

void EpubReaderDrawerActivity::moveR3TextFocus() {
  r3TextFocusOnly = true;
  requestUpdate();
}

bool EpubReaderDrawerActivity::handleR3TextButtonInput() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (r3TextEditing) {
      r3TextEditing = false;
      moveR3TextFocus();
      return true;
    }
    showR3Panel(true);
    return true;
  }
  constexpr int rowCount = kR3TextRowCount;
  const auto focusedRow = [this] { return static_cast<R3TextRow>(r3TextFocus); };
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (r3TextFocus < 0) {
      r3TextFocus = 0;
    } else {
      const auto row = focusedRow();
      if (row >= R3TextRow::Font) {
        onR3TextControl(row, R3TextControl::Tap);
        return true;
      }
      if (r3TextRowActive(row)) r3TextEditing = !r3TextEditing;
    }
    moveR3TextFocus();
    return true;
  }
  bool handled = false;
  buttonNavigator.onNextRelease([&] {
    if (r3TextEditing) {
      stepR3Text(focusedRow(), 1);
    } else {
      r3TextFocus = static_cast<int8_t>((r3TextFocus + 1) % rowCount);
      moveR3TextFocus();
    }
    handled = true;
  });
  buttonNavigator.onPreviousRelease([&] {
    if (r3TextEditing) {
      stepR3Text(focusedRow(), -1);
    } else {
      r3TextFocus = static_cast<int8_t>(r3TextFocus <= 0 ? rowCount - 1 : r3TextFocus - 1);
      moveR3TextFocus();
    }
    handled = true;
  });
  return handled;
}

void EpubReaderDrawerActivity::buildR3TextPane(UiApp::ScreenType& screen) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int lineWidth = width - 2 * kMargin;
  const int right = width - kMargin;
  drawerHandleRect = {};
  const auto hit = [&screen](const Rect& rect, const R3TextRow row, const R3TextControl control) {
    screen.frame().hit(toUi(rect), ACTION_R3,
                       static_cast<int16_t>(kR3TextBase + static_cast<int>(row) * 4 + static_cast<int>(control)),
                       fui::InputTouch);
  };
  const auto focused = [this](const R3TextRow row) { return r3TextFocus == static_cast<int>(row); };
  const auto baselineIn = [this](const Rect& box, const int font) {
    return OrbitInkUi::middleBaseline(renderer, font, box.y, box.height - kRule);
  };

  // Everything but the specimen, which renderPreview() has just drawn.
  renderer.fillRect(0, 0, width, kSpecimenTop, false);
  renderer.fillRect(0, kSpecimenBottom, width, height - kSpecimenBottom, false);
  MenuPage::drawHeader(renderer, tr(STR_MENU_TEXT));
  // Back returns to the reading menu (onR3Event).
  screen.frame().hit(toUi(MenuPage::backRect()), ACTION_R3, static_cast<int16_t>(kR3TextBase - 1), fui::InputTouch);
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawRule(renderer, kMargin, kSpecimenBand, lineWidth);
  OrbitInkUi::drawCaps(renderer, OrbitInkType::kicker(), Rect{kMargin, 182, lineWidth, 28}, 204, tr(STR_TEXT_PREVIEW),
                       0);
#endif
  OrbitInkUi::drawRule(renderer, kMargin, kSpecimenBottom, lineWidth);

  // The five lines, by R3TextRow.
  static constexpr StrId labels[] = {StrId::STR_TEXT_SIZE, StrId::STR_TEXT_LINE_SPACING, StrId::STR_TEXT_MARGINS,
                                     StrId::STR_TEXT_DARKNESS_SHORT, StrId::STR_TEXT_WEIGHT};
  const int valueFont = MenuPage::valueFont();
#if ORBITINK_UI_DENSITY_HIGH
  const int labelFont = OrbitInkType::body();
  const int signFont = OrbitInkType::actionOutline();
#else
  constexpr int labelFont = UI_12_FONT_ID;
  constexpr int signFont = SMALL_FONT_ID;
#endif
  char buffer[64];
  for (int i = 0; i < static_cast<int>(std::size(labels)); i++) {
    const auto row = static_cast<R3TextRow>(i);
    const Rect line{kMargin, kLinesTop + i * kLineHeight, lineWidth, kLineHeight};
    const char* value = r3TextValue(row, buffer, sizeof(buffer));
    const int valueWidth = renderer.getTextWidth(valueFont, value);
    int labelRight = right - valueWidth;
    if (!r3TextRowActive(row)) {
      // No effect with this font or this mode: the reason in place of the controls.
      OrbitInkUi::drawText(renderer, valueFont, Rect{line.x, line.y, line.width, line.height},
                           baselineIn(line, valueFont), value, OrbitInkUi::Align::End);
    } else {
      const int stepY = line.y + kStepTop;
      const Rect plus{right - kStepWidth, stepY, kStepWidth, kStepHeight};
      const Rect valueBox{plus.x - kStepSpace - valueWidth, line.y, valueWidth, line.height};
      const Rect minus{valueBox.x - kStepSpace - kStepWidth, stepY, kStepWidth, kStepHeight};
      labelRight = minus.x;
      const bool editing = focused(row) && r3TextEditing;
      for (const Rect& box : {minus, plus}) {
        renderer.drawRoundedRect(box.x, box.y, box.width, box.height, kFrame, kOutlineRadius, true);
        OrbitInkUi::toneOutline(renderer, box, kOutlineRadius);
        // U+2212, as wide as the plus.
        OrbitInkUi::drawText(renderer, signFont, box, OrbitInkUi::middleBaseline(renderer, signFont, box.y, box.height),
                             box.x == plus.x ? "+" : "\xE2\x88\x92", OrbitInkUi::Align::Center, EpdFontFamily::BOLD);
      }
      OrbitInkUi::drawText(renderer, valueFont, valueBox, baselineIn(line, valueFont), value);
      if (editing) OrbitInkUi::drawFocus(renderer, Rect{minus.x - 4, line.y, right - minus.x + 8, line.height});
      // The hit boxes take the line's height and half of the value between them.
      const int middle = valueBox.x + valueBox.width / 2;
      hit(Rect{minus.x, line.y, middle - minus.x, line.height}, row, R3TextControl::Minus);
      hit(Rect{middle, line.y, right - middle, line.height}, row, R3TextControl::Plus);
    }
    OrbitInkUi::drawText(renderer, labelFont,
                         Rect{line.x, line.y, std::max(1, labelRight - r3(12) - line.x), line.height},
                         baselineIn(line, labelFont), I18N.get(labels[i]));
    OrbitInkUi::drawRule(renderer, line.x, line.y + line.height - kRule, line.width);
    if (focused(row) && !r3TextEditing) OrbitInkUi::drawFocus(renderer, line);
  }

  const auto choice = [&](const int index, const R3TextRow row, const StrId label, const freeink::Icon& icon) {
    const Rect rect{kMargin, kChoicesTop + index * kChoiceHeight, lineWidth, kChoiceHeight};
    MenuPage::Row item;
    item.label = I18N.get(label);
    item.value = r3TextValue(row, buffer, sizeof(buffer));
    item.icon = &icon;
    item.strongValue = false;
    MenuPage::drawRow(renderer, rect, item, focused(row));
    hit(rect, row, R3TextControl::Tap);
  };
  choice(0, R3TextRow::Font, StrId::STR_TEXT_FONT, ORBITINK_ICON(font));
  choice(1, R3TextRow::Justify, StrId::STR_TEXT_JUSTIFY, ORBITINK_ICON(layout));

  // Every other text setting, then Done, which closes the menu.
  const Rect done{right - kDoneWidth, kFootTop, kDoneWidth, kFootHeight};
  const Rect options{kMargin, kFootTop, done.x - r3(8) - kMargin, kFootHeight};
#if ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawArrowLink(renderer, OrbitInkType::link(), options, baselineIn(options, OrbitInkType::link()),
                            tr(STR_TEXT_OPTIONS));
  if (focused(R3TextRow::Options)) OrbitInkUi::drawFocus(renderer, options);
  OrbitInkUi::drawButton(renderer, done, tr(STR_TEXT_DONE), true, focused(R3TextRow::Done));
#else
  OrbitInkUi::drawButton(renderer, options, tr(STR_TEXT_OPTIONS), false, focused(R3TextRow::Options));
  OrbitInkUi::drawButton(renderer, done, tr(STR_TEXT_DONE), true, focused(R3TextRow::Done));
#endif
  hit(options, R3TextRow::Options, R3TextControl::Tap);
  hit(done, R3TextRow::Done, R3TextControl::Tap);
}
