#include "FrontlightPanelActivity.h"

#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <I18n.h>
#include <Memory.h>
#include <OrbitInkHalFrontlight.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "activities/RenderLock.h"
#include "activities/home/BookActions.h"
#include "activities/settings/SettingsActivity.h"
#include "components/DrawerHandle.h"
#include "components/HeaderDate.h"
#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/ReaderBookSummary.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/frontlightHeaderIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/readingStatsIcons.h"
#include "components/icons/tablerIcons.h"
#include "components/icons/touchscreenStateIcons.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "util/BatteryLevel.h"
#include "util/ReaderBookProgress.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_BRIGHTNESS = 1;
constexpr fui::ActionId ACTION_WARMTH = 2;
constexpr fui::ActionId ACTION_TOGGLE = 3;
constexpr fui::ActionId ACTION_BRIGHTNESS_STEP = 4;
constexpr fui::ActionId ACTION_WARMTH_STEP = 5;
constexpr fui::ActionId ACTION_QUICK = 6;
constexpr fui::ActionId ACTION_DISMISS = 7;
constexpr int BRIGHTNESS_STEP = 5;
constexpr int FINE_STEP = 1;
constexpr int HEADER_ICON_SIZE = 24;
constexpr int HEADER_BUTTON_WIDTH = 64;
constexpr int HEADER_CONTENT_BOTTOM_GAP = 8;
constexpr int ACTION_BAR_HEIGHT = 58;

uint8_t percentFromPermille(const int16_t permille) {
  int value = (static_cast<int>(permille) * 100 + 500) / 1000;
  if (value < 0) value = 0;
  if (value > 100) value = 100;
  return static_cast<uint8_t>(value);
}

// The OrbitInk panel (portrait, interface v10), native px from the top of the screen without
// an open book: the light's label and switch, its slider between two step buttons, the same
// for the warmth, the actions two by two, the battery and Done.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kR3LightTop = 164, kR3KickerBase = 201, kR3Label = 249, kR3WarmthLabel = 402, kR3Switch = 210,
              kR3SwitchWidth = 148, kR3SwitchHeight = 58, kR3Inset = 58, kR3Slider = 272, kR3Button = 78,
              kR3Warmth = 153, kR3LightEnd = 372, kR3Actions = 386, kR3ActionStep = 80, kR3ActionWidth = 290,
              kR3Battery = 552, kR3BatteryHeight = 70, kR3Done = 646, kR3DoneHeight = 76, kR3DoneWidth = 162,
              kR3BookLine = 30, kR3BookSaving = 0, kR3TrackGap = 27;
#else
constexpr int kR3LightTop = 113, kR3KickerBase = 0, kR3Label = 158, kR3WarmthLabel = 302, kR3Switch = 113,
              kR3SwitchWidth = 107, kR3SwitchHeight = 72, kR3Inset = 24, kR3Slider = 192, kR3Button = 72,
              kR3Warmth = 122, kR3LightEnd = 291, kR3Actions = 304, kR3ActionStep = 80, kR3ActionWidth = 248,
              kR3Battery = 469, kR3BatteryHeight = 74, kR3Done = 556, kR3DoneHeight = 59, kR3DoneWidth = 504,
              kR3BookLine = 26, kR3BookSaving = 22, kR3TrackGap = 27;
#endif
constexpr int kR3Foot = 8, kR3ActionHeight = 72;

fui::Rect toUi(const Rect& rect) {
  return fui::Rect{static_cast<int16_t>(rect.x), static_cast<int16_t>(rect.y), static_cast<int16_t>(rect.width),
                   static_cast<int16_t>(rect.height)};
}

fui::SheetProps frontlightSheetProps() {
  fui::SheetProps sheet;
  sheet.anchor = fui::SheetEdge::Top;
  sheet.dismissAction = ACTION_DISMISS;
  sheet.radius = 0;
  return sheet;
}
}  // namespace

FrontlightPanelActivity::FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                 FrontlightPanelContext context)
    : Activity("FrontlightPanel", renderer, mappedInput),
      context(std::move(context)),
      drawerState(this->context.drawerState),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();
  if (context.activeReaderBook) {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }

  // The HAL is the live source of truth; SETTINGS only mirrors it for boot.
  brightness = Frontlight.brightness();
  warmth = Frontlight.warmth();
  observedLightOn = Frontlight.isOn();
  initialInversion = SETTINGS.screenInverted;
  initialTouchscreenDisabled = SETTINGS.disableReaderTouchscreen;
  mappedInput.setReaderTouchscreenOverride(true);

  uiReady = false;
  redrawTouches.reset();
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_BRIGHTNESS, &FrontlightPanelActivity::onBrightnessEvent, this);
  app.on(ACTION_WARMTH, &FrontlightPanelActivity::onWarmthEvent, this);
  app.on(ACTION_TOGGLE, &FrontlightPanelActivity::onToggleEvent, this);
  app.on(ACTION_BRIGHTNESS_STEP, &FrontlightPanelActivity::onBrightnessStepEvent, this);
  app.on(ACTION_WARMTH_STEP, &FrontlightPanelActivity::onWarmthStepEvent, this);
  app.on(ACTION_QUICK, &FrontlightPanelActivity::onQuickActionEvent, this);
  app.on(ACTION_DISMISS, &FrontlightPanelActivity::onDismissEvent, this);
  app.setScreen(&FrontlightPanelActivity::panelScreen, this);
  prepareReaderDetailsLayout();
  requestUpdate();
}

void FrontlightPanelActivity::onExit() {
  // Debounced persistence: one SPIFFS write on close, never per slider tick.
  const bool inversionChanged = initialInversion != static_cast<bool>(SETTINGS.screenInverted);
  const bool touchscreenChanged = initialTouchscreenDisabled != static_cast<bool>(SETTINGS.disableReaderTouchscreen);
  const bool frontlightChanged = !context.showReaderDetails &&
                                 (SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
                                  SETTINGS.frontlightOn != (Frontlight.isOn() ? 1 : 0));
  if (frontlightChanged || inversionChanged || touchscreenChanged) {
    if (!context.showReaderDetails) {
      SETTINGS.frontlightBrightness = brightness;
      SETTINGS.frontlightWarmth = warmth;
      SETTINGS.frontlightOn = Frontlight.isOn() ? 1 : 0;
    }
    // The drawer can be opened over a dictionary or another reader child.
    // Find the owning reader so its per-book values stay out of the global file.
    activityManager.persistGlobalSettings();
  }
  mappedInput.setReaderTouchscreenOverride(false);
  Activity::onExit();
}

void FrontlightPanelActivity::onExternalFrontlightChange() {
  brightness = Frontlight.brightness();
  warmth = Frontlight.warmth();
  observedLightOn = Frontlight.isOn();
  requestUpdate();
}

void FrontlightPanelActivity::onBrightnessEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->brightness = percentFromPermille(event.dragPermille);
  Frontlight.setBrightness(self->brightness);
  // Adjusting brightness while off is an obvious "I want light" intent.
  Frontlight.setOn(true);
  self->observedLightOn = true;
}

void FrontlightPanelActivity::onWarmthEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<FrontlightPanelActivity*>(user);
  if (event.dragPermille < 0) return;
  self->warmth = percentFromPermille(event.dragPermille);
  Frontlight.setWarmth(self->warmth);
}

void FrontlightPanelActivity::onBrightnessStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustBrightness(event.value * FINE_STEP);
}

void FrontlightPanelActivity::onWarmthStepEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->adjustWarmth(event.value * FINE_STEP);
}

void FrontlightPanelActivity::onToggleEvent(const fui::ActionEvent&, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->toggleLight();
}

void FrontlightPanelActivity::onQuickActionEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->activateQuickAction(event.value);
}

void FrontlightPanelActivity::onDismissEvent(const fui::ActionEvent&, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->close();
}

void FrontlightPanelActivity::adjustBrightness(const int delta) {
  int next = static_cast<int>(brightness) + delta;
  if (next < 0) next = 0;
  if (next > 100) next = 100;
  if (next == brightness) return;
  brightness = static_cast<uint8_t>(next);
  Frontlight.setBrightness(brightness);
  Frontlight.setOn(true);
  observedLightOn = true;
  requestUpdate();
}

void FrontlightPanelActivity::adjustWarmth(const int delta) {
  int next = static_cast<int>(warmth) + delta;
  if (next < 0) next = 0;
  if (next > 100) next = 100;
  if (next == warmth) return;
  warmth = static_cast<uint8_t>(next);
  Frontlight.setWarmth(warmth);
  requestUpdate();
}

void FrontlightPanelActivity::toggleLight() {
  Frontlight.setOn(!Frontlight.isOn());
  observedLightOn = Frontlight.isOn();
  requestUpdate();
}

void FrontlightPanelActivity::toggleReaderTouchscreen() {
  SETTINGS.disableReaderTouchscreen = SETTINGS.disableReaderTouchscreen ? 0 : 1;
  BookActions::showTouchscreenToast(renderer);
  requestUpdate();
}

void FrontlightPanelActivity::close() {
  FrontlightPanelResult result;
  result.state = drawerState;
  result.activeEpub = context.activeEpub;
  result.ttfRenderingChanged = ttfRenderingChanged;
  result.bookPath = context.bookPath;
  setResult(ActivityResult(std::move(result)));
  finish();
}

void FrontlightPanelActivity::openReadingStats() {
  if (!context.showReadingStatsAction || !SETTINGS.shouldTrackReadingStats()) return;
  if (!context.readingStatsActivity && context.sourceActivity) {
    context.readingStatsActivity = context.sourceActivity->createFrontlightReadingStatsActivity();
  }
  if (!context.readingStatsActivity) return;
  startActivityForResult(std::move(context.readingStatsActivity), [this](const ActivityResult&) { close(); });
}

void FrontlightPanelActivity::openGlobalSettings() {
  // A drawer over Settings must not end the outer screen's edit session.
  const bool startedGlobalEdit = activityManager.beginGlobalSettingsEdit();
  auto settings = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, true, true);
  if (!settings) {
    LOG_ERR("LIGHT", "OOM opening Settings from frontlight panel");
    if (startedGlobalEdit) activityManager.endGlobalSettingsEdit();
    return;
  }
  startActivityForResult(std::move(settings), [this, startedGlobalEdit](const ActivityResult& result) {
    if (const auto* options = std::get_if<TtfRenderOptionsResult>(&result.data)) {
      ttfRenderingChanged = ttfRenderingChanged || options->activeFamilyChanged;
    }
    if (startedGlobalEdit) activityManager.endGlobalSettingsEdit();
    close();
  });
}

void FrontlightPanelActivity::openSyncDialog() {
  // BookOrbit is this fork's sync provider; KOReader-compatible sync is offered
  // through Sync Book.
  static constexpr std::array<StrId, 4> OPTIONS = {StrId::STR_BOOKORBIT_SYNC_ENTRY, StrId::STR_SYNC_BOOK,
                                                   StrId::STR_NEARBY_POSITION_SYNC_ENTRY, StrId::STR_SEND_NEARBY_BOOK};
  static constexpr std::array<FrontlightPanelAction, 4> ACTIONS = {
      FrontlightPanelAction::BookOrbitSync, FrontlightPanelAction::SyncProgress,
      FrontlightPanelAction::NearbyPositionSync, FrontlightPanelAction::SendNearbyBook};
  drawerState.syncDialogOpen = true;
  // Upstream keeps every row visible and greys out what the context cannot serve;
  // the fork's row set differs (BookOrbit first, KOReader behind its build switch),
  // so the flags are derived from ACTIONS instead of hard-coded by index. Book-bound
  // actions need a book path (the reader passes its own, the other screens the
  // highlighted book's); the KOReader and Nearby position syncs additionally need
  // that book to be an EPUB.
  const bool hasBook = !context.bookPath.empty();
  const bool canSyncBookProgress = FsHelpers::hasEpubExtension(context.bookPath);
  std::vector<bool> disabled;
  disabled.reserve(ACTIONS.size());
  for (const FrontlightPanelAction action : ACTIONS) {
    const bool needsEpub =
        action == FrontlightPanelAction::SyncProgress || action == FrontlightPanelAction::NearbyPositionSync;
    disabled.push_back(needsEpub ? !canSyncBookProgress : !hasBook);
  }
  optionPopup.show(StrId::STR_SYNC_AND_TRANSFER, OPTIONS.data(), OPTIONS.size(), -1, [this](const int index) {
    drawerState.syncDialogOpen = false;
    FrontlightPanelResult panelResult;
    panelResult.state = drawerState;
    panelResult.activeEpub = context.activeEpub;
    panelResult.bookPath = context.bookPath;
    if (index >= 0 && index < static_cast<int>(ACTIONS.size())) panelResult.action = ACTIONS[index];
    setResult(ActivityResult(std::move(panelResult)));
    finish();
  });
  optionPopup.setDisabledOptions(std::move(disabled));
  // In the order of ACTIONS.
  optionPopup.setIcons(
      {&ORBITINK_ICON(bookorbit), &ORBITINK_ICON(sync), &ORBITINK_ICON(sync), &ORBITINK_ICON(transfer)});
  optionPopup.setCancelCallback([this] { closeSyncDialog(); });
  requestUpdate();
}

void FrontlightPanelActivity::closeSyncDialog() {
  drawerState.syncDialogOpen = false;
  close();
}

void FrontlightPanelActivity::activateQuickAction(const int index) {
  if (index < 0 || index >= 5) return;
  if (index == 0 && !context.showReadingStatsAction) return;
  drawerState.selectedAction = static_cast<int8_t>(index);
  switch (index) {
    case 0:
      openReadingStats();
      return;
    case 1:
      openSyncDialog();
      return;
    case 2:
      SETTINGS.screenInverted = SETTINGS.screenInverted ? 0 : 1;
      display.setInverted(SETTINGS.screenInverted != 0);
      requestUpdate();
      return;
    case 3:
      openGlobalSettings();
      return;
    case 4:
      toggleReaderTouchscreen();
      return;
  }
}

bool FrontlightPanelActivity::handleHomeGesture() {
  if (context.activeReaderBook) {
    activityManager.goHome();
    return true;
  }
  close();
  return true;
}

void FrontlightPanelActivity::loop() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  // A power-button shortcut can change the light globally while this panel is
  // open. Keep the panel's state and eventual persistence in sync.
  if (!context.showReaderDetails && observedLightOn != Frontlight.isOn()) {
    observedLightOn = Frontlight.isOn();
    requestUpdate();
  }

  const Rect homeButton = homeButtonRect();
  if (context.activeReaderBook &&
      mappedInput.wasTapInRect(homeButton.x, homeButton.y, homeButton.width, homeButton.height)) {
    activityManager.goHome();
    return;
  }

  if (DrawerHandle::wasDismissSwipe(mappedInput, drawerHandleRect, fui::SheetEdge::Top)) {
    close();
    return;
  }

  static constexpr fui::ActionId kTapActions[] = {ACTION_BRIGHTNESS,      ACTION_WARMTH,      ACTION_TOGGLE,
                                                  ACTION_BRIGHTNESS_STEP, ACTION_WARMTH_STEP, ACTION_QUICK,
                                                  ACTION_DISMISS};
  const auto tapTarget = [this](const int16_t x, const int16_t y) {
    return RedrawTouchQueue::targetAt(app, x, y, kTapActions);
  };
  fui::InputSnapshot snap{};
  const bool touched = redrawTouches.next(uiReady, touchSnapshotFrom(mappedInput), snap, tapTarget);
  if (uiReady) {
    if (touched) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) {
        if (event.dragPermille >= 0) draggingSlider = true;
        return;
      }
    }
    if (draggingSlider) {
      // Drag ended (possibly off the slider): swallow the release's swipe so
      // it can't double as the left-edge back gesture and close the panel.
      if (!snap.touchHeld) draggingSlider = false;
      return;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!context.showReaderDetails) toggleLight();
    return;
  }

  if (context.showReaderDetails) return;

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left},
                                       [this] { adjustBrightness(-BRIGHTNESS_STEP); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right},
                                       [this] { adjustBrightness(BRIGHTNESS_STEP); });
}

bool FrontlightPanelActivity::r3Applies() const {
  const auto orientation = renderer.getOrientation();
  return OrbitInkUi::chromeApplies() && !context.showReaderDetails &&
         (orientation == GfxRenderer::Orientation::Portrait ||
          orientation == GfxRenderer::Orientation::PortraitInverted);
}

// How far an open book's progress line pushes the light down.
int FrontlightPanelActivity::r3BookShift() const { return showsBookProgress() ? kR3BookLine : 0; }

// The same with the warmth's slider, for what comes under the light.
int FrontlightPanelActivity::r3LowerShift() const {
  return r3BookShift() + (Frontlight.hasColorTemperature() ? kR3Warmth : 0);
}

Rect FrontlightPanelActivity::r3DoneRect() const {
  // With a book open the battery is one line: the row gives back most of the progress line.
  const int y = kR3Done + r3LowerShift() - (showsBookProgress() ? kR3BookSaving : 0);
  const int width = std::min(kR3DoneWidth, renderer.getScreenWidth() - 2 * OrbitInkTokens::kMargin);
  return Rect{OrbitInkTokens::kMargin, y, width, kR3DoneHeight};
}

bool FrontlightPanelActivity::showsR3Stats() const {
  return context.activeReaderBook && context.showReadingStatsAction;
}

Rect FrontlightPanelActivity::r3StatsButtonRect() const { return OrbitInkUi::headingSecondActionRect(renderer); }

Rect FrontlightPanelActivity::homeButtonRect() const {
  if (r3Applies()) return OrbitInkUi::headingActionRect(renderer);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  return Rect{header.x + header.width - HEADER_BUTTON_WIDTH, header.y, HEADER_BUTTON_WIDTH, header.height};
}

int FrontlightPanelActivity::computePanelBottom() {
  // Mirror buildPanelScreen's takeTop/spacer sequence so the frame, content
  // margin, and dismiss threshold land on the same edge.
  const auto tokens = uiThemeTokens(uiTarget);
  const int16_t lh = uiTarget.lineHeight(tokens.bodyText.font);
  int y = TouchHeaderBackButton::contentTop(renderer, mappedInput);
  showChapterLine = showsBookProgress() && !context.bookDetails.chapter.empty();
  if (r3Applies()) return renderer.getScreenHeight();
  if (context.showReaderDetails) {
    const int16_t titleLh = uiTarget.lineHeight(tokens.titleText.font);
    y += tokens.spaceLg * 2;
    y += titleLh * static_cast<int>(readerTitleLines.size());
    if (!readerTitleLines.empty()) y += tokens.spaceLg;
    if (!context.bookDetails.chapter.empty() || !context.bookDetails.author.empty()) {
      y += lh + tokens.spaceLg;
    }
    y += lh;
    y += tokens.spaceLg * 3 + ACTION_BAR_HEIGHT;
    const auto sheet = frontlightSheetProps();
    return y + DrawerHandle::bandHeight(sheet);
  }
  // The warmth row adds one row, its label line, and one gap of each size.
  const int warmthRows = static_cast<int>(Frontlight.hasColorTemperature());
  const int rowCount = 2 + warmthRows;
  const int largeGapCount = 3 + warmthRows;
  const int smallGapCount = 1 + warmthRows;
  const auto sheet = frontlightSheetProps();
  const auto safe = uiTarget.deviceContext().safeArea;
  const int maxBottom = renderer.getScreenHeight() - safe.bottom;
  const auto bottom = [&] {
    return y + bookSummaryHeight() + rowCount * panelRowHeight + warmthRows * lh + largeGapCount * panelSpaceLg +
           smallGapCount * panelSpaceSm + ACTION_BAR_HEIGHT + DrawerHandle::bandHeight(sheet);
  };
  const int minRowHeight = std::max<int>(tokens.minTouchSize, lh);
  const auto fit = [&] {
    panelRowHeight = tokens.rowHeight;
    panelSpaceSm = tokens.spaceSm;
    panelSpaceLg = tokens.spaceLg;
    // Preserve Large text, the action bar, and the close handle. Spend less on
    // blank spacing first, then on the two-line list padding these single-line
    // controls inherited from the shared theme.
    while (bottom() > maxBottom && panelSpaceLg > 2) --panelSpaceLg;
    while (bottom() > maxBottom && panelSpaceSm > 2) --panelSpaceSm;
    while (bottom() > maxBottom && panelRowHeight > minRowHeight) --panelRowHeight;
  };
  fit();
  // The chapter line is the only optional content; give it up before the
  // handle would be pushed off screen.
  if (bottom() > maxBottom && showChapterLine) {
    showChapterLine = false;
    fit();
  }
  return std::min(bottom(), maxBottom);
}

void FrontlightPanelActivity::prepareReaderDetailsLayout() {
  readerTitleLines.clear();
  if (!context.showReaderDetails || context.bookDetails.title.empty()) return;
  const auto tokens = uiThemeTokens(uiTarget);
  const int16_t sideInset = static_cast<int16_t>(tokens.spaceLg * 2);
  const int width = std::max<int>(1, renderer.getScreenWidth() - sideInset * 2);
  readerTitleLines = renderer.wrappedText(renderer.filenameFontId(uiScaleSpec().titleFontId),
                                          context.bookDetails.title.c_str(), width, 2, EpdFontFamily::BOLD);
}

void FrontlightPanelActivity::drawReaderDetails(fui::Screen<20>& screen) {
  FilenameUiFontScope fonts(uiTarget, renderer);
  const auto& theme = screen.theme();
  const fui::Insets sideInset{0, static_cast<int16_t>(theme.spaceLg * 2), 0, static_cast<int16_t>(theme.spaceLg * 2)};
  screen.spacer(static_cast<int16_t>(theme.spaceLg * 2));

  fui::TextStyle title = theme.titleText;
  title.bold = true;
  title.align = fui::TextAlign::Center;
  const int16_t titleLh = screen.target().lineHeight(title.font);
  for (const std::string& line : readerTitleLines) {
    screen.target().text(screen.takeTop(titleLh).inset(sideInset), line.c_str(), title);
  }
  if (!readerTitleLines.empty()) screen.spacer(theme.spaceLg);

  const char* subtitle =
      !context.bookDetails.chapter.empty() ? context.bookDetails.chapter.c_str() : context.bookDetails.author.c_str();
  fui::TextStyle body = theme.bodyText;
  body.align = fui::TextAlign::Center;
  const int16_t bodyLh = screen.target().lineHeight(body.font);
  if (subtitle[0] != '\0') {
    const std::string visible = renderer.truncatedText(renderer.filenameFontId(uiScaleSpec().bodyFontId), subtitle,
                                                       screen.body().width - sideInset.left - sideInset.right);
    screen.target().text(screen.takeTop(bodyLh, theme.spaceLg).inset(sideInset), visible.c_str(), body);
  }

  char progress[48];
  std::snprintf(progress, sizeof(progress), "%d%% %s", context.bookDetails.progressPercent, tr(STR_COMPLETE));
  screen.target().text(screen.takeTop(bodyLh).inset(sideInset), progress, body);
  screen.spacer(static_cast<int16_t>(theme.spaceLg * 3));
}

void FrontlightPanelActivity::panelScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->buildPanelScreen(screen);
}

void FrontlightPanelActivity::buildPanelScreen(UiApp::ScreenType& screen) {
  const auto& theme = screen.theme();
  const fui::SheetProps sheet = frontlightSheetProps();
  const auto safe = screen.device().safeRect();
  const fui::Rect sheetRect{safe.x, safe.y, safe.width,
                            static_cast<int16_t>(std::max(0, std::min<int>(panelBottom, safe.bottom()) - safe.y))};
  if (r3Applies()) {
    // A page of its own; an upward swipe from under Done still closes it.
    const Rect done = r3DoneRect();
    const int foot = done.y + done.height + kR3Foot;
    renderer.clearScreen();
    drawerHandleRect = toUi(Rect{0, foot, renderer.getScreenWidth(), renderer.getScreenHeight() - foot});
    setUiContentMargin(screen, renderer, fui::Insets{static_cast<int16_t>(OrbitInkTokens::kTitleTop), 0, 0, 0});
    buildR3Panel(screen);
    return;
  }
  fui::sheet(screen.frame(), sheetRect, sheet);
  // Body spans from below the header to the sheet's content edge. The grabber
  // owns the remaining band at the bottom of this top-anchored drawer.
  const fui::Rect sheetContent = fui::sheetContentRect(sheetRect, sheet);
  drawerHandleRect = DrawerHandle::registerTap(screen.frame(), sheetContent, sheet, ACTION_DISMISS);
  const int16_t bottomInset = static_cast<int16_t>(renderer.getScreenHeight() - sheetContent.bottom());
  setUiContentMargin(
      screen, renderer,
      fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput) + bookSummaryHeight()),
                  0, bottomInset, 0});

  const fui::Rect actionBar = screen.takeBottom(ACTION_BAR_HEIGHT);
#ifdef SIMULATOR
  simulatorActionBarTop = actionBar.y;
#endif
  const bool showStats = context.showReadingStatsAction;
  const int16_t slotCount = showStats ? 5 : 4;
  const int16_t slotWidth = static_cast<int16_t>(actionBar.width / slotCount);
  // OrbitInk chrome: the R3 icon set where it has the glyph (no moon in R3: dark mode keeps its own).
  const bool chrome = OrbitInkUi::chromeApplies();
  const std::array<fui::BitmapRef, 5> icons = {
      fui::bitmapFromIcon(chrome ? ORBITINK_ICON(stats) : icon_reading_stats_24),
      fui::bitmapFromIcon(chrome ? ORBITINK_ICON(web) : icon_transfer_24),
      fui::bitmapFromIcon(icon_tabler_moon_filled_24),
      fui::bitmapFromIcon(chrome ? ORBITINK_ICON(settings) : icon_sliders_horizontal_24),
      fui::bitmapFromIcon(
          chrome ? ORBITINK_ICON(touch)
                 : (SETTINGS.disableReaderTouchscreen ? icon_device_tablet_off_24 : icon_device_tablet_24))};
  for (int16_t slotIndex = 0; slotIndex < slotCount; ++slotIndex) {
    const int16_t i = showStats ? slotIndex : slotIndex + 1;
    const int16_t x = static_cast<int16_t>(actionBar.x + slotIndex * slotWidth);
    const int16_t width = slotIndex == slotCount - 1 ? static_cast<int16_t>(actionBar.right() - x) : slotWidth;
    const fui::Rect slot{x, actionBar.y, width, actionBar.height};
    screen.frame().hit(slot, ACTION_QUICK, i);
    screen.target().bitmap(slot, icons[static_cast<size_t>(i)], fui::BitmapMode::Center);
  }
  if (chrome) {
    // The R3 rule (2 px, on the margins) over the actions; a touch lock shows as a struck mark.
    screen.target().fill(
        fui::Rect{static_cast<int16_t>(OrbitInkTokens::kMargin), actionBar.y,
                  static_cast<int16_t>(renderer.getScreenWidth() - 2 * OrbitInkTokens::kMargin), OrbitInkTokens::kRule},
        fui::Paint::solid(fui::Color::Black));
    if (SETTINGS.disableReaderTouchscreen) {
      const int16_t slotIndex = showStats ? 4 : 3;
      const int16_t cx = static_cast<int16_t>(
          actionBar.x + slotIndex * slotWidth +
          (slotIndex == slotCount - 1 ? actionBar.right() - actionBar.x - slotIndex * slotWidth : slotWidth) / 2);
      const int16_t cy = static_cast<int16_t>(actionBar.y + actionBar.height / 2);
      const int16_t half = static_cast<int16_t>(OrbitInkTokens::kIcon / 2);
      renderer.drawLine(cx - half, cy - half, cx + half, cy + half, 2, true);
    }
  } else {
    screen.target().fill(fui::Rect{actionBar.x, actionBar.y, actionBar.width, 1}, fui::Paint::solid(fui::Color::Black));
  }

  if (context.showReaderDetails) {
    drawReaderDetails(screen);
    return;
  }

  const int16_t lh = screen.target().lineHeight(theme.bodyText.font);
  const int16_t rowH = panelRowHeight;
  const fui::Insets sideInset{0, static_cast<int16_t>(theme.spaceLg * 2), 0, static_cast<int16_t>(theme.spaceLg * 2)};
  char line[48];

  screen.spacer(panelSpaceLg);

  // Header row: "Brightness NN%" on the left, a tappable bulb icon on the right
  // that toggles the light — `lightbulb` when on, `lightbulb-off` when off (the
  // icon itself is the state indicator). Sharing a row with the label frees the
  // whole bottom toggle row, shrinking the panel.
  const fui::Rect headerRow = screen.takeTop(rowH, panelSpaceSm).inset(sideInset);
  snprintf(line, sizeof(line), "%s  %u%%", tr(STR_BRIGHTNESS), static_cast<unsigned>(brightness));
  const fui::BitmapRef lightIcon =
      chrome && Frontlight.isOn() ? fui::bitmapFromIcon(ORBITINK_ICON(light))
                                  : fui::bitmapFromIcon(Frontlight.isOn() ? icon_lightbulb_28 : icon_lightbulb_off_28);
  const int16_t iconW = static_cast<int16_t>(lightIcon.width);
  const int16_t iconH = static_cast<int16_t>(lightIcon.height);
  const fui::Rect iconRect{static_cast<int16_t>(headerRow.x + headerRow.width - iconW),
                           static_cast<int16_t>(headerRow.y + (rowH - iconH) / 2), iconW, iconH};
  const fui::Rect labelRect{headerRow.x, static_cast<int16_t>(headerRow.y + (rowH - lh) / 2),
                            static_cast<int16_t>(headerRow.width - iconW - theme.spaceMd), lh};
  fui::TextStyle labelStyle = theme.bodyText;
  labelStyle.bold = labelStyle.bold || chrome;
  screen.target().text(labelRect, line, labelStyle);
  // Keep the visible glyph aligned to the content inset, but let its touch
  // target fill the otherwise blank right edge and the adjacent row gaps.
  // This makes the control more forgiving without reaching the brightness
  // slider below.
  const int16_t hitW = static_cast<int16_t>(iconW + panelSpaceLg * 4);
  const fui::Rect hitRect{static_cast<int16_t>(headerRow.right() - hitW),
                          static_cast<int16_t>(headerRow.y - panelSpaceSm),
                          static_cast<int16_t>(hitW + sideInset.right), static_cast<int16_t>(rowH + panelSpaceSm * 2)};
  screen.frame().hit(hitRect, ACTION_TOGGLE);
  screen.target().bitmap(iconRect, lightIcon, fui::BitmapMode::Center);

  addStepSlider(screen, screen.takeTop(rowH, panelSpaceLg).inset(sideInset), brightness, ACTION_BRIGHTNESS,
                ACTION_BRIGHTNESS_STEP);

  if (Frontlight.hasColorTemperature()) {
    snprintf(line, sizeof(line), "%s  %u%%", tr(STR_WARMTH), static_cast<unsigned>(warmth));
    screen.target().text(screen.takeTop(lh, panelSpaceSm).inset(sideInset), line, labelStyle);
    addStepSlider(screen, screen.takeTop(rowH, panelSpaceLg).inset(sideInset), warmth, ACTION_WARMTH,
                  ACTION_WARMTH_STEP);
  }

  screen.spacer(panelSpaceLg);
#ifdef SIMULATOR
  simulatorContentBottom = screen.contentRect().y;
#endif
}

void FrontlightPanelActivity::buildR3Panel(UiApp::ScreenType& screen) {
  using namespace OrbitInkTokens;
  using OrbitInkUi::Align;
  const int width = renderer.getScreenWidth();
  const int shift = r3BookShift();
  screen.frame().hit(toUi(OrbitInkUi::headingBackRect()), ACTION_DISMISS, 0, fui::InputTouch);
  if (showsR3Stats()) screen.frame().hit(toUi(r3StatsButtonRect()), ACTION_QUICK, 0);

  char percent[16];
  char line[64];
#if ORBITINK_UI_DENSITY_HIGH
  const int labelFont = uiFont(UiFace::Sans700, 30, 0, true);
#else
  constexpr int labelFont = UI_12_FONT_ID;
#endif
  const auto label = [&](const int baseline, const char* name, const uint8_t value) {
    BookOrbitHomeText::formatPercent(value, percent, sizeof(percent));
    snprintf(line, sizeof(line), "%s · %s", name, percent);
    OrbitInkUi::drawText(renderer, labelFont,
                         Rect{kR3Inset, baseline - r3(24), width - 2 * kR3Inset - kR3SwitchWidth - r3(8), r3(32)},
                         baseline, line, Align::Start, EpdFontFamily::BOLD);
  };

  const bool on = Frontlight.isOn();
  const Rect lightSwitch{width - kR3Inset - kR3SwitchWidth, kR3Switch + shift, kR3SwitchWidth, kR3SwitchHeight};
#if ORBITINK_UI_DENSITY_HIGH
  // The lighting group on its grey, under its small title.
  OrbitInkUi::fadeSurface(
      renderer,
      Rect{kMargin, kR3LightTop + shift, width - 2 * kMargin, kR3LightEnd - kR3LightTop + r3LowerShift() - shift}, 120,
      kSurfaceLight, kSurface, 100, kSurfaceRadius);
  char kicker[40];
  BookOrbitHomeText::copyUppercase(tr(STR_FRONTLIGHT_KICKER), kicker, sizeof(kicker));
  OrbitInkUi::drawText(renderer, OrbitInkType::kicker(), Rect{kR3Inset, kR3LightTop + shift, r3(300), r3(40)},
                       kR3KickerBase + shift, kicker);
  label(kR3Label + shift, tr(STR_BRIGHTNESS), brightness);
#else
  label(kR3Label + shift, tr(STR_FRONTLIGHT), brightness);
#endif
  const char* state = on ? tr(STR_LIGHT_STATE_ON) : tr(STR_LIGHT_STATE_OFF);
#if ORBITINK_UI_DENSITY_HIGH
  // Black and twice as thick when on.
  renderer.drawRoundedRect(lightSwitch.x, lightSwitch.y, lightSwitch.width, lightSwitch.height, on ? 2 : 1,
                           kOutlineRadius, true);
  if (!on) OrbitInkUi::toneOutline(renderer, lightSwitch, kOutlineRadius);
  OrbitInkUi::drawButtonFace(renderer, lightSwitch, state, &ORBITINK_SMALL_ICON(light), false, true,
                             OrbitInkType::actionOutline());
#else
  OrbitInkUi::drawButton(renderer, lightSwitch, state, false, false, &ORBITINK_SMALL_ICON(light));
  // A solid switch with the small label: the primary button's font is too wide here.
  if (on) renderer.invertRect(lightSwitch.x + 1, lightSwitch.y + 1, lightSwitch.width - 2, lightSwitch.height - 2);
#endif
  screen.frame().hit(toUi(lightSwitch), ACTION_TOGGLE, 0, fui::InputTouch);
  addR3Slider(screen, kR3Slider + shift, brightness, ACTION_BRIGHTNESS, ACTION_BRIGHTNESS_STEP);
  if (Frontlight.hasColorTemperature()) {
    label(kR3WarmthLabel + shift, tr(STR_WARMTH), warmth);
    addR3Slider(screen, kR3Slider + shift + kR3Warmth, warmth, ACTION_WARMTH, ACTION_WARMTH_STEP);
  }

  const int lower = r3LowerShift();
  const int actionsTop = kR3Actions + lower;
#if !ORBITINK_UI_DENSITY_HIGH
  OrbitInkUi::drawRule(renderer, kMargin, kR3LightEnd + lower, width - 2 * kMargin);
#endif
#ifdef SIMULATOR
  simulatorContentBottom = kR3LightEnd + lower;
  simulatorActionBarTop = showsR3Stats() ? 0 : actionsTop;
#endif

  // The quick actions two by two; a mode that is on shows as a solid button.
  struct Item {
    int16_t action;
    StrId label;
    const freeink::Icon& icon;
    bool active;
  };
#if ORBITINK_UI_DENSITY_HIGH
  const freeink::Icon& nightIcon = ORBITINK_STATUS_ICON(night);
#define QUICK_ICON(name) ORBITINK_STATUS_ICON(name)
#else
  const freeink::Icon& nightIcon = ORBITINK_SMALL_ICON(display);
#define QUICK_ICON(name) ORBITINK_SMALL_ICON(name)
#endif
  const Item sync{1, StrId::STR_SYNC_AND_TRANSFER, QUICK_ICON(sync), false};
  const Item night{2, StrId::STR_NIGHT_MODE, nightIcon, SETTINGS.screenInverted != 0};
  const Item settings{3, StrId::STR_SETTINGS_TITLE, QUICK_ICON(controls), false};
  const Item touch{4, StrId::STR_TOUCH_LOCK, QUICK_ICON(touch), SETTINGS.disableReaderTouchscreen != 0};
#undef QUICK_ICON
#if ORBITINK_UI_DENSITY_HIGH
  const Item items[] = {night, touch, sync, settings};
#else
  const Item items[] = {sync, night, settings, touch};
#endif
  for (int slot = 0; slot < 4; slot++) {
    const Item& item = items[slot];
    const int x = slot % 2 == 0 ? kMargin : width - kMargin - kR3ActionWidth;
    const Rect rect{x, actionsTop + slot / 2 * kR3ActionStep, kR3ActionWidth, kR3ActionHeight};
    drawR3Action(rect, item.icon, I18N.get(item.label), item.active);
    screen.frame().hit(toUi(rect), ACTION_QUICK, item.action);
  }
  drawR3Battery(kR3Battery + lower);
  const Rect done = r3DoneRect();
  OrbitInkUi::drawButton(renderer, done, tr(STR_TEXT_DONE), true);
  screen.frame().hit(toUi(done), ACTION_DISMISS, 0, fui::InputTouch);
}

// One action: an outlined button on the A4, a ruled row on the 4 Plus.
void FrontlightPanelActivity::drawR3Action(const Rect& rect, const freeink::Icon& icon, const char* label,
                                           const bool active) {
#if ORBITINK_UI_DENSITY_HIGH
  using namespace OrbitInkTokens;
  constexpr int kIconInset = 4, kTextInset = 41, kStep = 29;
  drawLucideIcon(renderer, icon, rect.x + kIconInset, rect.y + (rect.height - icon.h) / 2);
  const int textX = rect.x + kTextInset;
  const int room = rect.x + rect.width - textX - (active ? 28 : 0);
  const int font = uiFont(UiFace::Sans650, 26);
  const bool two = renderer.getTextWidth(font, label) > room;
  const int first = OrbitInkUi::middleBaseline(renderer, font, rect.y, rect.height) - (two ? kStep / 2 : 0);
  OrbitInkUi::drawWrapped(renderer, font, Rect{textX, rect.y, room, rect.height}, first, kStep, label, 2);
  if (active) {
    // A mode that is on: a check mark at the row's end.
    const int x = rect.x + rect.width - 16;
    const int y = rect.y + rect.height / 2;
    renderer.drawLine(x - 8, y + 2, x - 2, y + 8, 2, true);
    renderer.drawLine(x - 2, y + 8, x + 8, y - 2, 2, true);
  }
  OrbitInkUi::drawRule(renderer, rect.x, rect.y + rect.height - 1, rect.width);
#else
  OrbitInkUi::drawButton(renderer, rect, label, false, false, &icon);
  if (active) renderer.invertRect(rect.x + 1, rect.y + 1, rect.width - 2, rect.height - 2);
#endif
}

void FrontlightPanelActivity::drawR3Battery(const int y) {
  using namespace OrbitInkTokens;
  using OrbitInkUi::Align;
  const int width = renderer.getScreenWidth() - 2 * kMargin;
  const int right = kMargin + width;
  const int height = kR3BatteryHeight - (showsBookProgress() ? kR3BookSaving : 0);
  const bool known = powerManager.batteryPercentageKnown();
  const uint16_t percent = battery_level::shown(known, known ? powerManager.getBatteryPercentage() : 0);
  char figure[16] = "-";
  if (percent <= 100) BookOrbitHomeText::formatPercent(static_cast<uint8_t>(percent), figure, sizeof(figure));
  char state[64];
  snprintf(state, sizeof(state), "%s · %s", figure, gpio.isUsbConnected() ? tr(STR_ON_CHARGE) : tr(STR_ON_BATTERY));
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kTextX = 81;
  OrbitInkUi::drawBattery(renderer, kMargin, y + (height - kSmallIcon) / 2, kSmallIcon, percent);
  const int font = OrbitInkType::body();
  const int middle = OrbitInkUi::middleBaseline(renderer, font, y, height);
  OrbitInkUi::drawRule(renderer, kMargin, y, width);
  OrbitInkUi::drawText(renderer, font, Rect{kTextX, y, width / 2, height}, middle, tr(STR_BATTERY));
  OrbitInkUi::drawText(renderer, OrbitInkType::strong(), Rect{kMargin + width / 2, y, width / 2, height}, middle,
                       gpio.isUsbConnected() ? state : figure, Align::End);
#else
  constexpr int kTextX = 63;
  OrbitInkUi::drawBattery(renderer, kMargin, y + (height - kIcon) / 2, kIcon, percent);
  const int middle = y + (height + renderer.getFontAscenderSize(UI_12_FONT_ID) * 3 / 4) / 2;
  const bool oneLine = showsBookProgress();
  OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{kTextX, y, width / 2, height}, oneLine ? middle : y + 34,
                       tr(STR_BATTERY), Align::Start, EpdFontFamily::BOLD);
  if (oneLine) {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin + width / 2, y, width / 2, height}, middle, state,
                         Align::End);
  } else {
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kTextX, y, right - kTextX, height}, y + 59, state);
  }
#endif
  OrbitInkUi::drawRule(renderer, kMargin, y + height - 1, width);
}

// A slider between its two step buttons: a 7 px track and a white knob over it.
void FrontlightPanelActivity::addR3Slider(UiApp::ScreenType& screen, const int y, const uint8_t value,
                                          const fui::ActionId sliderAction, const fui::ActionId stepAction) {
  using namespace OrbitInkTokens;
  const int size = kR3Button;
  const int middle = y + size / 2;
  const Rect minus{kR3Inset, y, size, size};
  const Rect plus{renderer.getScreenWidth() - kR3Inset - size, y, size, size};
  for (const Rect& button : {minus, plus}) {
#if ORBITINK_UI_DENSITY_HIGH
    const int font = OrbitInkType::strong();
    renderer.fillRect(button.x, button.y, button.width, button.height, false);
    renderer.drawRoundedRect(button.x, button.y, button.width, button.height, kFrame, kOutlineRadius, true);
    OrbitInkUi::toneOutline(renderer, button, kOutlineRadius);
    const int baseline = OrbitInkUi::middleBaseline(renderer, font, button.y, button.height);
#else
    constexpr int font = UI_12_FONT_ID;
    OrbitInkUi::drawCard(renderer, button);
    const int baseline = middle + 9;
#endif
    // U+2212, as wide as the plus.
    OrbitInkUi::drawText(renderer, font, button, baseline, button.x == minus.x ? "−" : "+", OrbitInkUi::Align::Center,
                         EpdFontFamily::BOLD);
  }
  screen.frame().hit(toUi(minus), stepAction, -1, fui::InputTouch);
  screen.frame().hit(toUi(plus), stepAction, +1, fui::InputTouch);

  const int left = minus.x + size + kR3TrackGap;
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kSliderTrack = kTrack, kKnobWidth = 16, kKnobHeight = 27;
#else
  constexpr int kSliderTrack = 7, kKnobWidth = 17, kKnobHeight = 25;
#endif
  const Rect track{left, middle - kSliderTrack / 2, plus.x - kR3TrackGap - left, kSliderTrack};
  OrbitInkUi::drawProgress(renderer, track, value * 10);
  // The knob is centred on the value, up to half of it past the track's ends.
  const int knobX = left + track.width * value / 100 - kKnobWidth / 2;
  const int knobY = middle - kKnobHeight / 2;
  renderer.fillRect(knobX, knobY, kKnobWidth, kKnobHeight, false);
  renderer.drawRect(knobX, knobY, kKnobWidth, kKnobHeight, 2, true);
  screen.frame().hit(toUi(Rect{track.x, y, track.width, size}), sliderAction, 0, fui::InputTouch | fui::InputDrag);
}

void FrontlightPanelActivity::drawHeader() {
  if (r3Applies()) {
    OrbitInkUi::drawStatusBand(renderer);
    // Over a book, Home and its statistics stay one touch away.
    OrbitInkUi::drawHeader(renderer, tr(STR_QUICK_SETTINGS), true,
                           context.activeReaderBook ? &ORBITINK_ICON(home) : nullptr,
                           showsR3Stats() ? &ORBITINK_ICON(stats) : nullptr);
    return;
  }
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);

  char date[32] = {};
  const char* title = context.showReaderDetails ? "" : tr(STR_FRONTLIGHT);
  int titleFontId = UI_12_FONT_ID;
  if (context.showReaderDetails) {
    if (formatHeaderDateText(date, sizeof(date))) title = date;
    titleFontId = UI_10_FONT_ID;
  } else if (context.activeReaderBook && !context.bookTitle.empty()) {
    title = context.bookTitle.c_str();
    titleFontId = renderer.filenameFontId(UI_10_FONT_ID);
  } else if (formatHeaderDateText(date, sizeof(date))) {
    title = date;
    titleFontId = UI_10_FONT_ID;
  }

  // Reuse the normal header chrome so the drawer retains its separator, clock,
  // and battery indicator. The date remains deliberately smaller than a page
  // title, matching its secondary status role.
  // The panel is a global overlay even when it was opened from a reader. Its
  // clock and battery therefore follow the outside-reader visibility settings.
  GUI.drawHeader(renderer, header, "", nullptr, false);
  if (OrbitInkUi::chromeApplies()) {
    // OrbitInk chrome: the status band, then the date (or the open book) on the heading line.
    using namespace OrbitInkTokens;
    const int right = context.activeReaderBook ? homeButtonRect().x - kGap : header.x + header.width - kMargin;
    const int width = std::max(0, right - kMargin);
    const int font = renderer.filenameFontId(OrbitInkUi::valueFont(renderer, DISPLAY_FONT_ID, title, width));
    OrbitInkUi::drawText(renderer, font, Rect{kMargin, kTitleTop, width, kTitleHeight}, kTitleBaseline, title,
                         OrbitInkUi::Align::Start, EpdFontFamily::BOLD);
    if (context.activeReaderBook) {
      const Rect button = homeButtonRect();
      const auto& icon = ORBITINK_ICON(home);
      drawLucideIcon(renderer, icon, button.x + (button.width - icon.w) / 2, kTitleTop + (kTitleHeight - icon.h) / 2);
    }
    return;
  }
  // Keep the title/date in the header's lower lane. The status chrome above
  // owns the clock and battery, so centering across the whole header crowds it.
  const int headerBottom = header.y + header.height;
  const int titleY = headerBottom - HEADER_CONTENT_BOTTOM_GAP - renderer.getLineHeight(titleFontId);
  const bool showBookTitle = !context.showReaderDetails && context.activeReaderBook && !context.bookTitle.empty();
  if (showBookTitle) {
    const auto tokens = uiThemeTokens(uiTarget);
    const Rect homeButton = homeButtonRect();
    const int titleX = header.x + tokens.headerSidePadding;
    const int titleRight = homeButton.x - tokens.spaceSm;
    const int titleWidth = std::max(0, titleRight - titleX);
    const std::string visibleTitle = renderer.truncatedText(titleFontId, title, titleWidth, EpdFontFamily::BOLD);
    renderer.drawText(titleFontId, titleX, titleY, visibleTitle.c_str(), true, EpdFontFamily::BOLD);
  } else {
    UITheme::drawCenteredText(renderer, header, titleFontId, titleY, title, true);
  }

  if (context.activeReaderBook) {
    const Rect button = homeButtonRect();
    uiTarget.bitmap(fui::Rect{static_cast<int16_t>(button.x + (button.width - HEADER_ICON_SIZE) / 2),
                              static_cast<int16_t>(headerBottom - HEADER_CONTENT_BOTTOM_GAP - HEADER_ICON_SIZE),
                              HEADER_ICON_SIZE, HEADER_ICON_SIZE},
                    fui::bitmapFromIcon(icon_home_24), fui::BitmapMode::Center);
  }
}

bool FrontlightPanelActivity::showsBookProgress() const {
  return context.activeReaderBook && !context.showReaderDetails && !context.bookDetails.title.empty();
}

const char* FrontlightPanelActivity::bookSummaryChapter() const {
  return showChapterLine ? context.bookDetails.chapter.c_str() : nullptr;
}

int FrontlightPanelActivity::bookSummaryHeight() const {
  return showsBookProgress() ? ReaderBookSummary::height(renderer, bookSummaryChapter()) : 0;
}

void FrontlightPanelActivity::drawBookProgress() {
  if (!showsBookProgress()) return;
  const int y = TouchHeaderBackButton::contentTop(renderer, mappedInput);
  char progress[96];
  formatReaderBookProgress(progress, sizeof(progress), context.bookDetails.chapterPage,
                           context.bookDetails.chapterPageCount, context.bookDetails.chapterPageCountEstimated,
                           context.bookDetails.progressPercent);
  if (r3Applies()) {
    using namespace OrbitInkTokens;
    // The chapter is in the reading menu this panel opens from.
    const int width = renderer.getScreenWidth() - 2 * kMargin;
    const int top = kR3LightTop;
    OrbitInkUi::drawText(renderer, SMALL_FONT_ID, Rect{kMargin, top - r3(8), width, r3(28)}, top + r3(12), progress);
    return;
  }
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  ReaderBookSummary::draw(renderer, Rect{safe.x, y, safe.width, 0}, bookSummaryChapter(), progress);
}

void FrontlightPanelActivity::addStepSlider(UiApp::ScreenType& screen, const fui::Rect& row, const uint8_t value,
                                            const fui::ActionId sliderAction, const fui::ActionId stepAction) {
  const auto& theme = screen.theme();
  const int16_t stepWidth = row.height;
  const fui::Rect minusHit{row.x, row.y, stepWidth, row.height};
  const fui::Rect plusHit{static_cast<int16_t>(row.right() - stepWidth), row.y, stepWidth, row.height};

  fui::TextStyle glyph = theme.bodyText;
  glyph.align = fui::TextAlign::Center;
  const int16_t lineHeight = screen.target().lineHeight(glyph.font);
  const int16_t glyphY = static_cast<int16_t>(row.y + (row.height - lineHeight) / 2);
  screen.target().text(fui::Rect{minusHit.x, glyphY, stepWidth, lineHeight}, "-", glyph);
  screen.target().text(fui::Rect{plusHit.x, glyphY, stepWidth, lineHeight}, "+", glyph);
  screen.frame().hit(minusHit, stepAction, -1, fui::InputTouch);
  screen.frame().hit(plusHit, stepAction, +1, fui::InputTouch);

  fui::SliderProps slider;
  slider.value = value;
  slider.max = 100;
  slider.action = sliderAction;
  slider.inputMask = fui::InputTouch | fui::InputDrag;
  const int16_t sideGap = static_cast<int16_t>(stepWidth + theme.spaceSm);
  fui::slider(screen.frame(), row.inset(fui::Insets{0, sideGap, 0, sideGap}), slider);
}

void FrontlightPanelActivity::render(RenderLock&&) {
  // Overlay drop-down: keep the framebuffer content (the reader/menu we opened
  // over) intact below the panel; only the fitted panel is repainted. No full
  // clearScreen — same as the theme popups draw over the current frame.
  panelBottom = computePanelBottom();
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  drawHeader();
  drawBookProgress();

  // The dialog is the topmost layer.
  if (optionPopup.isActive()) optionPopup.render(renderer);

  renderer.displayBuffer();
}

#ifdef SIMULATOR
Rect FrontlightPanelActivity::simulatorCloseRect() const {
  if (r3Applies()) return r3DoneRect();
  return Rect{drawerHandleRect.x, drawerHandleRect.y, drawerHandleRect.width, drawerHandleRect.height};
}

freeink::ui::Rect FrontlightPanelActivity::simulatorQuickActionRect(const int index) const {
  freeink::ui::Interaction hit;
  for (int y = simulatorActionBarTop; y < renderer.getScreenHeight(); y += 4) {
    for (int x = 0; x < renderer.getScreenWidth(); x += 4) {
      if (app.hitPublished(x, y, ACTION_QUICK, hit) && hit.value == index) return hit.rect;
    }
  }
  return {};
}
#endif
