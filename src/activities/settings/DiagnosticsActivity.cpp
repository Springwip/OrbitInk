#include "DiagnosticsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/themes/bookorbit/BookOrbitHomeTiles.h"

namespace fui = freeink::ui;
namespace {
enum Row {
  Journal,
  Ram,
  Psram,
  FirmwareSpace,
  SdCard,
  Vcom,
  Battery,
  BatteryUse,
  Sync,
  ServerInfo,
  LastSync,
  LastStart,
  LastBench,
  RowCount
};
constexpr StrId labels[] = {StrId::STR_DIAG_JOURNAL,   StrId::STR_DIAG_RAM,         StrId::STR_DIAG_PSRAM,
                            StrId::STR_DIAG_FIRMWARE,  StrId::STR_DIAG_SD,          StrId::STR_DIAG_VCOM,
                            StrId::STR_BATTERY,        StrId::STR_DIAG_BATTERY_USE, StrId::STR_BOOKORBIT_SYNC,
                            StrId::STR_DIAG_SERVER,    StrId::STR_DIAG_LAST_SYNC,   StrId::STR_DIAG_LAST_START,
                            StrId::STR_DIAG_LAST_BENCH};
static_assert(sizeof(labels) / sizeof(labels[0]) == RowCount);

// Popup choices, in order. Index 0 cancels.
constexpr StrId ACTIONS[] = {StrId::STR_CANCEL, StrId::STR_DIAG_RUN_BENCH, StrId::STR_DIAG_EXPORT,
                             StrId::STR_DIAG_CLEAR};
enum Action { CancelAction, BenchAction, ExportAction, ClearAction };

unsigned long kib(uint64_t bytes) { return static_cast<unsigned long>(bytes / 1024); }

// The summary's tiles: two rows of two, each a rule, a label, a big number and a line
// under it, in the BookOrbit Home's style (design system: Diagnostics).
constexpr int kTileHeight = ORBITINK_UI_PX(112);
constexpr int kTileGap = ORBITINK_UI_PX(8);
constexpr int kSummaryHeight = 2 * kTileHeight + kTileGap;
constexpr int kBarTop = ORBITINK_UI_PX(73);
constexpr int kBarHeight = ORBITINK_UI_PX(7);
constexpr int kTilePad = ORBITINK_UI_PX(12);

// "92.9" or "92,9": a tenth-precision value in the UI language's decimal mark.
void formatTenths(char* out, size_t size, uint32_t tenths) {
  snprintf(out, size, tr(STR_DIAG_TILE_DECIMAL_FORMAT), static_cast<unsigned>(tenths / 10),
           static_cast<unsigned>(tenths % 10));
}

struct Tile {
  const char* label;
  char value[16];
  const char* unit;
  char caption[48];
  float fraction;  // the bar, or negative for none: only for a real share of a known whole
};

void drawTile(const BookOrbitHomeTiles& tiles, const Rect& rect, const Tile& tile) {
  tiles.drawTileHeader(rect, tile.label);
  tiles.drawBigValue(rect, tile.value, tile.unit);
  if (tile.fraction >= 0.0f) {
    tiles.drawProgressBar(rect.x + kTilePad, rect.y + kBarTop, rect.width - 2 * kTilePad, kBarHeight, tile.fraction);
  }
  if (tile.caption[0]) tiles.drawTileFooter(rect, tile.caption);
}
}  // namespace

DiagnosticsActivity::DiagnosticsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Diagnostics", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void DiagnosticsActivity::refreshSnapshot() {
  Diagnostics::capture(snapshot);
  if (!benchKnown && snapshot.lastBench[0]) benchKnown = Diagnostics::parseBenchRow(snapshot.lastBench, bench);
}

void DiagnosticsActivity::onEnter() {
  Activity::onEnter();
  refreshSnapshot();
  applySharedUiTheme(app, uiTarget);
  app.on(1, &DiagnosticsActivity::onActions, this);
  app.setScreen(&DiagnosticsActivity::screen, this);
  requestUpdate();
}

void DiagnosticsActivity::loop() {
  if (pendingAction != 0) {
    const int action = pendingAction;
    pendingAction = 0;
    runAction(action);
    return;
  }
  RenderLock lock(*this);
  if (actionsPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (uiReady) {
    auto input = touchSnapshotFrom(mappedInput);
#if CROSSINK_APP_CAP_TOUCH
    if (mappedInput.wasSwipe() != MappedInputManager::SwipeDir::None) {
      input.touchPressed = false;
      input.touchReleased = true;
      input.touchX = -1;
      input.touchY = -1;
    }
#endif
    if (input.touchPressed || input.touchReleased) {
      const bool wasTouchActive = app.touchActive();
      const auto event = app.route(input);
      if (app.invalidated() || wasTouchActive != app.touchActive()) requestUpdate();
      if (event) return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    chooseAction();
    return;
  }
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finishAfterBackPress();
    return;
  }
  const auto scroll = [this](int delta) {
    const int next = scrollListBy(topIndex, delta, visibleRows, RowCount);
    if (next != topIndex) {
      topIndex = next;
      requestUpdate();
    }
  };
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    scroll(swipe == MappedInputManager::SwipeDir::Up ? visibleRows : -visibleRows);
    return;
  }
  buttonNavigator.onNextRelease([&] { scroll(visibleRows); });
  buttonNavigator.onPreviousRelease([&] { scroll(-visibleRows); });
}

void DiagnosticsActivity::onActions(const fui::ActionEvent&, void* user) {
  auto& self = *static_cast<DiagnosticsActivity*>(user);
  self.app.clearTapFlash();
  self.chooseAction();
}

void DiagnosticsActivity::chooseAction() {
  actionsPopup.show(StrId::STR_DIAG_ACTIONS, ACTIONS, sizeof(ACTIONS) / sizeof(ACTIONS[0]), 0, [this](int index) {
    if (index == CancelAction) return;
    // Show the "working" state first; the action runs on the next loop() with the screen up to date.
    status = StrId::STR_DIAG_WORKING;
    hasResult = false;
    pendingAction = index;
    requestUpdate();
  });
  requestUpdate();
}

void DiagnosticsActivity::runAction(const int index) {
  switch (index) {
    case BenchAction: {
      {
        // The display part paints a test pattern: no render may interleave with it.
        RenderLock lock(*this);
        bench = Diagnostics::runBenchmarks(renderer);
      }
      benchKnown = true;
      result = bench.ok ? StrId::STR_DIAG_BENCH_DONE : StrId::STR_DIAG_FAILED;
      fullRefreshNext = true;
      break;
    }
    case ExportAction:
      result = Diagnostics::exportReport() == Diagnostics::ExportResult::Saved ? StrId::STR_DIAG_EXPORTED
                                                                               : StrId::STR_DIAG_FAILED;
      break;
    case ClearAction:
      result = Diagnostics::clearAll() ? StrId::STR_DIAG_CLEARED : StrId::STR_DIAG_FAILED;
      benchKnown = false;
      break;
    default:
      break;
  }
  status = StrId::STR_DIAG_ACTIONS;
  hasResult = index == BenchAction || index == ExportAction || index == ClearAction;
  refreshSnapshot();
  RenderLock lock(*this);
  requestUpdate();
}

void DiagnosticsActivity::provideRow(void* user, uint16_t index, fui::ListItem& item) {
  auto& self = *static_cast<DiagnosticsActivity*>(user);
  const auto& s = self.snapshot;
  const auto& h = s.hardware;
  char* buf = self.valueBuffer;
  const size_t size = sizeof(self.valueBuffer);
  item.label = I18N.get(labels[index]);
  item.subtitle = tr(STR_UNAVAILABLE);
  switch (index) {
    case Journal:
      if (s.journal.active) {
        snprintf(buf, size, tr(STR_DIAG_JOURNAL_ON_FORMAT),
                 static_cast<unsigned long>((s.journal.writtenBytes + 1023) / 1024),
                 static_cast<unsigned long>(s.journal.droppedLines));
        item.subtitle = buf;
      } else {
        item.subtitle = tr(STR_OFF);
      }
      break;
    case Ram:
      if (h.simulated) {
        item.subtitle = tr(STR_ABOUT_SIMULATED);
      } else {
        snprintf(buf, size, tr(STR_DIAG_FREE_LARGEST_FORMAT), kib(h.internalFree), kib(h.internalLargest));
        item.subtitle = buf;
      }
      break;
    case Psram:
      if (h.simulated) {
        item.subtitle = tr(STR_ABOUT_SIMULATED);
      } else if (h.psramTotal) {
        snprintf(buf, size, tr(STR_DIAG_FREE_LARGEST_FORMAT), kib(h.psramFree), kib(h.psramLargest));
        item.subtitle = buf;
      } else {
        item.subtitle = tr(STR_ABOUT_NOT_PRESENT);
      }
      break;
    case FirmwareSpace:
      if (s.appPartitionBytes) {
        snprintf(buf, size, tr(STR_DIAG_FIRMWARE_FORMAT), kib(s.appBytes), kib(s.appPartitionBytes),
                 s.runningSlot ? s.runningSlot : "");
        item.subtitle = buf;
      } else if (h.simulated) {
        item.subtitle = tr(STR_ABOUT_SIMULATED);
      }
      break;
    case SdCard:
      if (h.simulated && h.sdReady) {
        item.subtitle = tr(STR_ABOUT_SIMULATED);
      } else if (h.sdReady && h.sdBytes) {
        if (s.sdUsedKnown) {
          snprintf(buf, size, tr(STR_DIAG_SD_USED_FORMAT), static_cast<unsigned long>(s.sdUsedBytes / (1024 * 1024)),
                   static_cast<unsigned long>(h.sdBytes / (1024 * 1024)));
        } else {
          snprintf(buf, size, "%lu MiB", static_cast<unsigned long>(h.sdBytes / (1024 * 1024)));
        }
        item.subtitle = buf;
      }
      break;
    case Vcom:
      switch (s.vcom.state) {
        case Diagnostics::VcomState::Simulated:
          item.subtitle = tr(STR_ABOUT_SIMULATED);
          break;
        case Diagnostics::VcomState::NotMeasured:
          item.subtitle = tr(STR_DIAG_VCOM_NOT_MEASURED);
          break;
        case Diagnostics::VcomState::Failed:
          item.subtitle = tr(STR_DIAG_VCOM_FAILED);
          break;
        case Diagnostics::VcomState::Partial:
        case Diagnostics::VcomState::Calibrated:
          snprintf(buf, size, tr(STR_DIAG_VCOM_MEASURED_FORMAT), s.vcom.value, s.vcom.readings);
          item.subtitle = buf;
          break;
        case Diagnostics::VcomState::Fixed:
          snprintf(buf, size, s.vcom.fromBuild ? tr(STR_DIAG_VCOM_BUILD_FORMAT) : tr(STR_DIAG_VCOM_DEFAULT_FORMAT),
                   s.vcom.millivolts);
          item.subtitle = buf;
          break;
        case Diagnostics::VcomState::NotApplicable:
          item.subtitle = tr(STR_NOT_SUPPORTED);
          break;
      }
      break;
    case Battery:
      if (s.batteryKnown) {
        if (s.batteryMillivolts) {
          snprintf(buf, size, "%u%%, %u mV%s%s", s.batteryPercent, s.batteryMillivolts,
                   s.chargingKnown && s.charging ? ", " : "",
                   s.chargingKnown && s.charging ? tr(STR_DIAG_CHARGING) : "");
        } else {
          snprintf(buf, size, "%u%%", s.batteryPercent);
        }
        item.subtitle = buf;
      }
      break;
    case BatteryUse: {
      // From the power journal, so only while the SD journal is on.
      if (s.awakeTenthsPerHour < 0 && s.sleepTenthsPerDay < 0) {
        item.subtitle = tr(STR_DIAG_BATTERY_USE_UNKNOWN);
        break;
      }
      char awake[48] = "";
      char asleep[48] = "";
      if (s.awakeTenthsPerHour >= 0)
        snprintf(awake, sizeof(awake), tr(STR_DIAG_AWAKE_RATE_FORMAT), s.awakeTenthsPerHour / 10,
                 s.awakeTenthsPerHour % 10);
      if (s.sleepTenthsPerDay >= 0)
        snprintf(asleep, sizeof(asleep), tr(STR_DIAG_ASLEEP_RATE_FORMAT), s.sleepTenthsPerDay / 10,
                 s.sleepTenthsPerDay % 10);
      snprintf(buf, size, "%s%s%s", awake, awake[0] && asleep[0] ? ", " : "", asleep);
      item.subtitle = buf;
      break;
    }
    case Sync:
      if (!s.bookOrbitConfigured) {
        item.subtitle = tr(STR_DIAG_SYNC_NO_ACCOUNT);
      } else {
        snprintf(buf, size, tr(STR_DIAG_SYNC_QUEUE_FORMAT), static_cast<unsigned long>(s.booksWaiting),
                 static_cast<unsigned long>(s.parkedPositions));
        item.subtitle = buf;
      }
      break;
    case ServerInfo:
      switch (BookOrbitServerInfo::verdict(s.server)) {
        case BookOrbitServerInfo::Verdict::NotChecked:
          item.subtitle = tr(STR_DIAG_SERVER_NOT_CHECKED);
          break;
        case BookOrbitServerInfo::Verdict::NoVersionRoute:
          item.subtitle = tr(STR_DIAG_SERVER_NO_ROUTE);
          break;
        case BookOrbitServerInfo::Verdict::Partial:
          snprintf(buf, size, tr(STR_DIAG_SERVER_OLD_FORMAT), s.server.version[0] ? s.server.version : "?");
          item.subtitle = buf;
          break;
        case BookOrbitServerInfo::Verdict::Compatible:
          snprintf(buf, size, tr(STR_DIAG_SERVER_OK_FORMAT), s.server.version[0] ? s.server.version : "?");
          item.subtitle = buf;
          break;
      }
      break;
    case LastSync:
      item.subtitle = s.lastSync[0] ? s.lastSync : tr(STR_DIAG_NONE);
      break;
    case LastStart:
      snprintf(buf, size, "%s, %s", Diagnostics::resetReasonName(s.resetReason), s.wakeRoute ? s.wakeRoute : "-");
      item.subtitle = buf;
      break;
    case LastBench:
      if (self.benchKnown) {
        const auto& b = self.bench;
        snprintf(buf, size, tr(STR_DIAG_BENCH_FORMAT), static_cast<unsigned long>(b.sdWriteKBps),
                 static_cast<unsigned long>(b.sdReadKBps), static_cast<unsigned long>(b.cpuMs),
                 static_cast<unsigned long>(b.displayFullMs), static_cast<unsigned long>(b.displayFastMs));
        item.subtitle = buf;
      } else {
        item.subtitle = tr(STR_DIAG_NONE);
      }
      break;
  }
}

void DiagnosticsActivity::screen(UiApp::ScreenType& screen, void* user) {
  auto& self = *static_cast<DiagnosticsActivity*>(user);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect header = TouchHeaderBackButton::headerRect(self.renderer, self.mappedInput);
  const auto safe = screen.frame().safeRect();
  const Rect hints =
      UITheme::getInstance().getScreenSafeArea(self.renderer, !self.mappedInput.hasTouchHardware(), false);
  const int contentTop = std::max({static_cast<int>(safe.y), header.y + header.height, hints.y});
  screen.setContentMargin(fui::Insets{static_cast<int16_t>(contentTop - safe.y),
                                      static_cast<int16_t>(std::max<int>(0, safe.right() - (hints.x + hints.width))),
                                      static_cast<int16_t>(std::max<int>(0, safe.bottom() - (hints.y + hints.height))),
                                      static_cast<int16_t>(std::max<int>(0, hints.x - safe.x))});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (self.mappedInput.hasTouchHardware()) {
    const int actionHeight = std::max<int>(TouchActionButtons::kDefaultHeight, screen.theme().rowHeight);
    const auto sideMargin = static_cast<int16_t>(metrics.listSidePadding);
    const auto actionRect = screen.take(fui::LayoutAnchor::Top, actionHeight, screen.theme().spaceSm)
                                .inset(fui::Insets{0, sideMargin, 0, sideMargin});
    const auto actions = TouchActionButtons::vertical(
        Rect{actionRect.x, actionRect.y, actionRect.width, actionRect.height}, 1, actionHeight, 0);
    screen.frame().hit(actionRect, 1, 0, fui::InputTouch);
    const auto state = screen.frame().stateFor(1);
    const int selected = fui::hasState(state, fui::StateActive) || fui::hasState(state, fui::StateFocused) ? 0 : -1;
    // The button the user tapped reports what the action did until the next one.
    const char* actionLabels[] = {I18N.get(self.hasResult ? self.result : self.status)};
    TouchActionButtons::draw(self.renderer, actions, actionLabels, 0, selected, uiScaleSpec().bodyFontId);
  }
  {
    screen.spacer(static_cast<int16_t>(screen.theme().spaceSm));
    const auto band = screen.take(fui::LayoutAnchor::Top, kSummaryHeight, screen.theme().spaceSm);
    // The tiles' text lines up with the list's: their rules start kTilePad inside them.
    const int inset = std::max(0, screen.theme().listInset + screen.theme().listSidePadding - kTilePad);
    self.summary = Rect{band.x + inset, band.y, band.width - 2 * inset, band.height};
  }
  fui::ListProps props;
  props.count = RowCount;
  props.rowProvider = &DiagnosticsActivity::provideRow;
  props.rowProviderCtx = &self;
  props.inputMask = fui::InputNone;
  props.labelText = screen.theme().bodyText;
  props.labelText.bold = true;
  props.labelText.maxLines = 1;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.bold = false;
  props.subtitleText.maxLines = 1;
  props.rowPaddingY = screen.theme().spaceSm;
  self.visibleRows =
      std::max<int>(1, configureUiList(props, screen.theme(), screen.body(), UiListRowType::WithSubtitle));
  self.topIndex = scrollListBy(self.topIndex, 0, self.visibleRows, RowCount);
  props.topIndex = self.topIndex;
  screen.list(props);
}

void DiagnosticsActivity::render(RenderLock&&) {
  if (actionsPopup.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware())
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_DIAG_CENTER), false);
  else
    GUI.drawHeader(renderer, header, tr(STR_DIAG_CENTER), hasResult ? I18N.get(result) : nullptr);
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  drawSummary();
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), I18N.get(status), tr(STR_DIR_UP),
                                            tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  // After the benchmark's test pattern, clear its ghosting once.
  renderer.displayBuffer(fullRefreshNext ? HalDisplay::FULL_REFRESH : HalDisplay::FAST_REFRESH);
  fullRefreshNext = false;
}

void DiagnosticsActivity::drawSummary() const {
  if (summary.height < kSummaryHeight) return;
  const auto& s = snapshot;
  const auto& h = s.hardware;
  const char* simulated = tr(STR_ABOUT_SIMULATED);
  Tile items[4]{};

  Tile& battery = items[0];
  battery.label = tr(STR_BATTERY);
  battery.fraction = -1.0f;
  if (s.batteryKnown) {
    snprintf(battery.value, sizeof(battery.value), "%u", s.batteryPercent);
    battery.unit = "%";
    battery.fraction = static_cast<float>(s.batteryPercent) / 100.0f;
    if (s.chargingKnown && s.charging) {
      snprintf(battery.caption, sizeof(battery.caption), "%s", tr(STR_DIAG_CHARGING));
    } else if (s.batteryMillivolts) {
      snprintf(battery.caption, sizeof(battery.caption), "%u mV", s.batteryMillivolts);
    }
  }

  Tile& firmware = items[1];
  firmware.label = tr(STR_DIAG_TILE_FIRMWARE);
  firmware.fraction = -1.0f;
  if (s.appPartitionBytes && s.appBytes <= s.appPartitionBytes) {
    const auto tenths = static_cast<uint32_t>((static_cast<uint64_t>(s.appBytes) * 1000 + s.appPartitionBytes / 2) /
                                              s.appPartitionBytes);
    formatTenths(firmware.value, sizeof(firmware.value), tenths);
    firmware.unit = "%";
    firmware.fraction = static_cast<float>(s.appBytes) / static_cast<float>(s.appPartitionBytes);
    snprintf(firmware.caption, sizeof(firmware.caption), tr(STR_DIAG_TILE_SLOT_FREE_FORMAT),
             kib(s.appPartitionBytes - s.appBytes));
  } else if (h.simulated) {
    snprintf(firmware.caption, sizeof(firmware.caption), "%s", simulated);
  }

  Tile& ram = items[2];
  ram.label = tr(STR_DIAG_TILE_RAM);
  ram.fraction = -1.0f;  // the internal heap's whole is not reported: no bar
  if (h.simulated) {
    snprintf(ram.caption, sizeof(ram.caption), "%s", simulated);
  } else {
    snprintf(ram.value, sizeof(ram.value), "%lu", kib(h.internalFree));
    ram.unit = tr(STR_UNIT_KIB);
    snprintf(ram.caption, sizeof(ram.caption), tr(STR_DIAG_TILE_LARGEST_FORMAT), kib(h.internalLargest));
  }

  Tile& psram = items[3];
  psram.label = tr(STR_DIAG_TILE_PSRAM);
  psram.fraction = -1.0f;
  if (h.simulated) {
    snprintf(psram.caption, sizeof(psram.caption), "%s", simulated);
  } else if (h.psramTotal) {
    formatTenths(psram.value, sizeof(psram.value),
                 static_cast<uint32_t>((static_cast<uint64_t>(h.psramFree) * 10 + 512 * 1024) / (1024 * 1024)));
    psram.unit = tr(STR_UNIT_MIB);
    psram.fraction = static_cast<float>(h.psramFree) / static_cast<float>(h.psramTotal);
    snprintf(psram.caption, sizeof(psram.caption), tr(STR_DIAG_TILE_OF_FORMAT),
             static_cast<unsigned long>((h.psramTotal + 512 * 1024) / (1024 * 1024)));
  } else {
    snprintf(psram.caption, sizeof(psram.caption), "%s", tr(STR_ABOUT_NOT_PRESENT));
  }

  // A value the device cannot give is a dash, never a made-up figure.
  for (auto& tile : items) {
    if (!tile.value[0]) snprintf(tile.value, sizeof(tile.value), "-");
  }
  const BookOrbitHomeTiles tiles(renderer);
  const int columnWidth = (summary.width - kTileGap) / 2;
  for (int i = 0; i < 4; ++i) {
    const int column = i % 2;
    const int row = i / 2;
    const Rect rect{summary.x + column * (columnWidth + kTileGap), summary.y + row * (kTileHeight + kTileGap),
                    column == 0 ? columnWidth : summary.width - columnWidth - kTileGap, kTileHeight};
    drawTile(tiles, rect, items[i]);
  }
}
