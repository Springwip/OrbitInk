#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AppVersion.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "ReleaseNotesActivity.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/CompactHeader.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/FirmwareVersion.h"
#include "network/OtaUpdater.h"
#include "util/SettingsBackup.h"

namespace {
constexpr int kCheckingPermille = 520;  // a check has no measure: its bar stays there

// "v0.1.0-beta.1" or "0.1.0-beta.1-eego_a4" read "0.1.0-beta.1".
void shownVersion(const char* in, char* out, const size_t size) {
  if (in && (in[0] == 'v' || in[0] == 'V')) ++in;
  snprintf(out, size, "%s", in ? in : "");
  static constexpr char kSuffix[] = "-" ORBITINK_FIRMWARE_DEVICE_TYPE;
  const size_t length = strlen(out);
  const size_t suffix = sizeof(kSuffix) - 1;
  if (length > suffix && strcmp(out + length - suffix, kSuffix) == 0) out[length - suffix] = '\0';
}

bool hasActiveWifiConnection() { return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0); }

StrId failureMessageFor(const OtaUpdater::OtaUpdaterError error) {
  if (error == OtaUpdater::HASH_MISMATCH_ERROR) return StrId::STR_UPDATE_HASH_MISMATCH;
  if (error == OtaUpdater::WRONG_DEVICE_ERROR) return StrId::STR_FIRMWARE_WRONG_DEVICE;
  if (error == OtaUpdater::SD_CARD_FULL_ERROR) return StrId::STR_SD_CARD_FULL;
  return StrId::STR_UPDATE_FAILED;
}

TouchActionButtons::Layout getOtaActionLayout(const GfxRenderer& renderer) {
  constexpr int sideMargin = 24;
  constexpr int bottomMargin = 12;
  constexpr int totalHeight = TouchActionButtons::kDefaultHeight * 2 + TouchActionButtons::kDefaultGap;
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  return TouchActionButtons::vertical(Rect{safe.x + sideMargin, safe.y + safe.height - bottomMargin - totalHeight,
                                           std::max(1, safe.width - sideMargin * 2), totalHeight},
                                      2);
}
}  // namespace

void OtaUpdateActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_ERR("OTA", "WiFi connection failed, exiting");
    finish();
    return;
  }

  {
    RenderLock lock(*this);
    state = CHECKING_FOR_UPDATE;
  }
  if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    LOG_ERR("OTA", "Checking update screen could not be rendered synchronously; aborting update check");
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    requestUpdate(true);
    return;
  }

  // Stable reads GitHub's latest final release; Beta reads the newest releases and keeps the
  // highest beta, release candidate or final (never an alpha).
  const uint8_t channel = SETTINGS.otaIncludePrereleases;
  updater.setIncludePrereleases(channel == CrossPointSettings::UPDATE_CHANNEL_BETA);
  updater.setMinimumReleaseRank(channel == CrossPointSettings::UPDATE_CHANNEL_BETA ? firmware_version::RANK_BETA
                                                                                   : firmware_version::RANK_ALPHA);
  const auto res = updater.checkForUpdate();
  if (res == OtaUpdater::NO_FINAL_RELEASE) {
    {
      RenderLock lock(*this);
      noFinalRelease = true;
      state = NO_UPDATE;
    }
    requestUpdate(true);
    return;
  }
  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update check failed: %d", res);
    {
      RenderLock lock(*this);
      failureMessage = failureMessageFor(res);
      state = FAILED;
    }
    requestUpdate(true);
    return;
  }

  if (!updater.isUpdateNewer()) {
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    requestUpdate(true);
    return;
  }

  {
    RenderLock lock(*this);
    state = WAITING_CONFIRMATION;
  }
  requestUpdate(true);
}

void OtaUpdateActivity::onEnter() {
  Activity::onEnter();
  sdFontSystem.releaseLoadedFont(renderer);

  if (hasActiveWifiConnection()) {
    onWifiSelectionComplete(true);
    return;
  }

  // Turn on WiFi immediately
  WiFi.mode(WIFI_STA);

  // Launch WiFi selection subactivity
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OtaUpdateActivity::onExit() {
  Activity::onExit();

  // Success path reboots via the SHUTTING_DOWN state's plain ESP.restart()
  // (loop() above) so the new firmware boots normally. Back-out paths land
  // here with wifi still active; silent-restart to free the LWIP/mbedTLS
  // fragmentation, same as the other wifi activities.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

// The Update page's panel for this state. `buffer` holds a text that is not a translation.
UpdatesR3::Panel OtaUpdateActivity::panel(char* buffer, const size_t size) const {
  UpdatesR3::Panel panel;
  switch (state) {
    case WAITING_CONFIRMATION:
      shownVersion(updater.getLatestVersion().c_str(), buffer, size);
      panel.title = tr(STR_NEW_UPDATE);
      panel.text = buffer;
      panel.offer = true;
      break;
    case UPDATE_IN_PROGRESS: {
      const uint64_t total = updater.getTotalSize();
      const uint64_t done = std::min<uint64_t>(updater.getProcessedSize(), total);
      panel.title = tr(STR_UPDATING);
      panel.permille = total > 0 ? static_cast<int>(done * 1000 / total) : 0;
      // Never 100 before the end.
      snprintf(buffer, size, tr(STR_MENU_PERCENT_FORMAT), std::min(panel.permille / 10, 99));
      panel.text = buffer;
      panel.note = tr(STR_FIRMWARE_UPDATE_DO_NOT_POWER_OFF);
      break;
    }
    case NO_UPDATE:
      panel.title = noFinalRelease ? tr(STR_UPDATE_NO_FINAL_RELEASE) : tr(STR_NO_UPDATE);
      if (noFinalRelease) panel.text = tr(STR_UPDATE_NO_FINAL_RELEASE_HINT);
      break;
    case FAILED:
      if (installing) {
        // Say that the running firmware is untouched.
        snprintf(buffer, size, "%s", tr(STR_UPDATES_R3_NOTHING_INSTALLED));
        panel.title = I18N.get(failureMessage);
        panel.text = buffer;
      } else {
        panel.title = tr(STR_UPDATES_R3_FAILED);
        panel.text = tr(STR_UPDATES_R3_FAILED_HINT);
      }
      break;
    default:
      panel.title = tr(STR_CHECKING_UPDATE);
      panel.permille = kCheckingPermille;
      break;
  }
  return panel;
}

void OtaUpdateActivity::renderUpdatesPage() {
  if (state == FINISHED || state == SHUTTING_DOWN) {
    UpdatesR3::drawFinished(renderer);
    renderer.displayBuffer(screenTransitionRefresh.modeFor(static_cast<uint8_t>(state)));
    return;
  }
  char buffer[96] = "";
  const UpdatesR3::Panel shown = panel(buffer, sizeof(buffer));
  if (state == UPDATE_IN_PROGRESS) {
    // Every 2 % at the most.
    const int percent = shown.permille / 10;
    if (percent / 2 == static_cast<int>(lastUpdaterPercentage) / 2) return;
    lastUpdaterPercentage = percent;
  }
  renderer.clearScreen();
  // Stable or Beta: the retired values (Alpha, SD card) never stay loaded.
  const char* channel = SETTINGS.otaIncludePrereleases == CrossPointSettings::UPDATE_CHANNEL_BETA
                            ? tr(STR_UPDATE_CHANNEL_BETA)
                            : tr(STR_UPDATE_CHANNEL_STABLE);
  const bool rows = state != UPDATE_IN_PROGRESS;
  UpdatesR3::draw(renderer, channel, &shown, UpdatesR3::Hit::None, rows);
  // Progress frames only move the bar: keep the unchanged title from being re-driven (A4).
  const auto mode = screenTransitionRefresh.modeFor(static_cast<uint8_t>(state));
  if (state == UPDATE_IN_PROGRESS && mode == HalDisplay::FAST_REFRESH) {
    renderer.displayProgressFrame();
  } else {
    renderer.displayBuffer(mode);
  }
}

// The page's rows answer here for what this screen does; the others go back to Settings, whose
// Update page has them.
bool OtaUpdateActivity::handleUpdatesPageInput() {
  if (!UpdatesR3::applies(renderer, mappedInput)) return false;
  if (state != WAITING_CONFIRMATION && state != FAILED && state != NO_UPDATE) return false;
  auto action = UpdatesR3::Hit::None;
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    char buffer[96] = "";
    const UpdatesR3::Panel shown = panel(buffer, sizeof(buffer));
    action = UpdatesR3::hitTest(renderer, x, y, &shown);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    action = state == WAITING_CONFIRMATION ? UpdatesR3::Hit::Install : UpdatesR3::Hit::Check;
  } else if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    action = UpdatesR3::Hit::Back;
  }
  switch (action) {
    case UpdatesR3::Hit::None:
      break;
    case UpdatesR3::Hit::Install:
      runUpdateInstall();
      break;
    case UpdatesR3::Hit::Check:
      installing = false;
      noFinalRelease = false;
      onWifiSelectionComplete(hasActiveWifiConnection());
      break;
    case UpdatesR3::Hit::Notes:
      startActivityForResult(
          std::make_unique<ReleaseNotesActivity>(renderer, mappedInput, ReleaseNotesActivity::Mode::FromSettings),
          [this](const ActivityResult&) { requestUpdate(); });
      break;
    default:
      finish();
      break;
  }
  return true;
}

void OtaUpdateActivity::render(RenderLock&&) {
  if (UpdatesR3::applies(renderer, mappedInput)) {
    renderUpdatesPage();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int pageWidth = safe.width;
  const int pageHeight = safe.height;

  renderer.clearScreen();

  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  const bool canGoBack = state == WAITING_CONFIRMATION || state == FAILED || state == NO_UPDATE;
  if (mappedInput.hasTouchHardware()) {
    if (canGoBack) {
      TouchHeaderBackButton::draw(renderer, header, tr(STR_UPDATE), false);
    } else {
      CompactHeader::drawTitle(renderer, tr(STR_UPDATE));
    }
  } else {
    GUI.drawHeader(renderer, header, tr(STR_UPDATE));
  }
  const auto height = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = safe.y + (pageHeight - height) / 2;

  float updaterProgress = 0;
  if (state == UPDATE_IN_PROGRESS) {
    updaterProgress = static_cast<float>(updater.getProcessedSize()) / static_cast<float>(updater.getTotalSize());
    // Only update every 2% at the most
    if (static_cast<int>(updaterProgress * 50) == lastUpdaterPercentage / 2) {
      return;
    }
    lastUpdaterPercentage = static_cast<int>(updaterProgress * 100);
  }

  if (state == CHECKING_FOR_UPDATE) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top, tr(STR_CHECKING_UPDATE));
  } else if (state == WAITING_CONFIRMATION) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top, tr(STR_NEW_UPDATE), true, EpdFontFamily::BOLD);
    // Both versions as the Updates page shows them: no "v" tag prefix, no device suffix.
    char current[48];
    char latest[48];
    shownVersion(AppVersion::version(), current, sizeof(current));
    shownVersion(updater.getLatestVersion().c_str(), latest, sizeof(latest));
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top + height + metrics.verticalSpacing,
                              (std::string(tr(STR_CURRENT_VERSION)) + current).c_str());
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top + height * 2 + metrics.verticalSpacing * 2,
                              (std::string(tr(STR_NEW_VERSION)) + latest).c_str(), true, EpdFontFamily::BOLD);

    if (mappedInput.hasTouch()) {
      const auto actions = getOtaActionLayout(renderer);
      const char* labels[] = {tr(STR_UPDATE), tr(STR_CANCEL)};
      TouchActionButtons::draw(renderer, actions, labels, 0, -1, UI_10_FONT_ID);
    }

    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), tr(STR_UPDATE), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == UPDATE_IN_PROGRESS) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top, tr(STR_UPDATING));

    int y = top + height + metrics.verticalSpacing;
    GUI.drawProgressBar(renderer,
                        Rect{safe.x + metrics.contentSidePadding, y, pageWidth - metrics.contentSidePadding * 2,
                             metrics.progressBarHeight},
                        static_cast<int>(updaterProgress * 100), 100);

    y += metrics.progressBarHeight + metrics.verticalSpacing;
    // BaseTheme::drawProgressBar draws the percentage. This line shows the
    // monotonic combined staging-and-flashing work instead.
    y += height + metrics.verticalSpacing;
    UITheme::drawCenteredText(
        renderer, safe, UI_10_FONT_ID, y,
        (std::to_string(updater.getProcessedSize()) + " / " + std::to_string(updater.getTotalSize())).c_str());
  } else if (state == NO_UPDATE) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top,
                              noFinalRelease ? tr(STR_UPDATE_NO_FINAL_RELEASE) : tr(STR_NO_UPDATE), true,
                              EpdFontFamily::BOLD);
    if (noFinalRelease) {
      UITheme::drawCenteredWrappedText(renderer, safe, UI_10_FONT_ID, top + height * 3 / 2,
                                       tr(STR_UPDATE_NO_FINAL_RELEASE_HINT), 3);
    }
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FAILED) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top, I18n::getInstance().get(failureMessage), true,
                              EpdFontFamily::BOLD);
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FINISHED) {
    UITheme::drawCenteredText(renderer, safe, UI_10_FONT_ID, top, tr(STR_UPDATE_COMPLETE), true, EpdFontFamily::BOLD);
    const int hintY = top + height + metrics.verticalSpacing;
    const Rect hintBounds{safe.x + metrics.contentSidePadding, hintY, pageWidth - metrics.contentSidePadding * 2,
                          safe.y + pageHeight - hintY};
    UITheme::drawCenteredWrappedText(renderer, hintBounds, UI_10_FONT_ID, hintY, tr(STR_UPDATE_RESTARTING), 3);
  }

  // Progress frames only move the bar: keep the unchanged title from being re-driven (A4).
  const auto mode = screenTransitionRefresh.modeFor(static_cast<uint8_t>(state));
  if (state == UPDATE_IN_PROGRESS && mode == HalDisplay::FAST_REFRESH) {
    renderer.displayProgressFrame();
  } else {
    renderer.displayBuffer(mode);
  }
}

void OtaUpdateActivity::runUpdateInstall() {
  {
    RenderLock lock(*this);
    failureMessage = StrId::STR_UPDATE_FAILED;
    installing = true;
    state = UPDATE_IN_PROGRESS;
  }
  if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    LOG_ERR("OTA", "Update progress screen could not be rendered synchronously; aborting OTA install");
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    requestUpdate(true);
    return;
  }
  // Settings files as this version wrote them, restorable if the new one misreads them.
  if (!SettingsBackup::create(SettingsBackupFormat::Reason::Update)) {
    LOG_ERR("OTA", "Settings backup before update failed; updating anyway");
  }
  progressPacer.reset();
  const auto res = updater.installUpdate(
      [](void* ctx) {
        // immediate=true notifies the render task directly. The default deferred path only
        // sets a flag consumed at the end of ActivityManager::loop(), which never runs while
        // installUpdate() blocks this task. One frame per 2 s at most (ProgressFramePacer).
        auto* self = static_cast<OtaUpdateActivity*>(ctx);
        if (self->progressPacer.due(self->updater.getProcessedSize(), self->updater.getTotalSize(), millis())) {
          self->requestUpdate(true);
        }
      },
      this);

  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update failed: %d", res);
    {
      RenderLock lock(*this);
      failureMessage = failureMessageFor(res);
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = FINISHED;
  }
  const auto renderResult = requestUpdateAndWait();
  if (renderResult == RequestUpdateResult::Rendered) {
    // Hold the completion screen briefly so the user sees it, then restart.
    delay(3000);
  } else {
    LOG_ERR("OTA", "Completion screen could not be rendered synchronously; restarting without sync confirmation");
  }
  {
    RenderLock lock(*this);
    state = SHUTTING_DOWN;
  }
}

void OtaUpdateActivity::loop() {
  if (handleUpdatesPageInput()) return;
  if ((state == WAITING_CONFIRMATION || state == FAILED || state == NO_UPDATE) &&
      TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    finish();
    return;
  }

  if (state == WAITING_CONFIRMATION) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasScreenTapped(x, y)) {
      const auto actions = getOtaActionLayout(renderer);
      const int action = TouchActionButtons::indexAt(actions, x, y);
      if (action == 0) {
        runUpdateInstall();
        return;
      }
      if (action == 1) {
        finish();
        return;
      }
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      runUpdateInstall();
      return;
    }

    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    }

    return;
  }

  if (state == FAILED) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
      finish();
    }
    return;
  }

  if (state == NO_UPDATE) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
      finish();
    }
    return;
  }

  if (state == SHUTTING_DOWN) {
    ESP.restart();
  }
}
