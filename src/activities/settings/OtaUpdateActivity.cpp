#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "AppVersion.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "UpdatesR3.h"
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

void OtaUpdateActivity::render(RenderLock&&) {
  if (state == FAILED && UpdatesR3::applies(renderer, mappedInput)) {
    // R3 11-firmware error: the Updates rows, what failed (nothing was installed) and Retry.
    renderer.clearScreen();
    // Stable or Beta: the retired values (Alpha, SD card) never stay loaded.
    const char* channel = SETTINGS.otaIncludePrereleases == CrossPointSettings::UPDATE_CHANNEL_BETA
                              ? tr(STR_UPDATE_CHANNEL_BETA)
                              : tr(STR_UPDATE_CHANNEL_STABLE);
    char error[160];
    snprintf(error, sizeof(error), "%s. %s", I18n::getInstance().get(failureMessage),
             tr(STR_UPDATES_R3_NOTHING_INSTALLED));
    UpdatesR3::draw(renderer, channel, error, false);
    renderer.displayBuffer(screenTransitionRefresh.modeFor(static_cast<uint8_t>(state)));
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
    UITheme::drawCenteredWrappedText(renderer, hintBounds, UI_10_FONT_ID, hintY, tr(STR_POWER_ON_HINT), 3);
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

  if (state == FAILED && UpdatesR3::applies(renderer, mappedInput)) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasScreenTapped(x, y)) {
      const auto hit = UpdatesR3::hitTest(renderer, x, y, true, false);
      if (hit == UpdatesR3::Hit::Retry) {
        onWifiSelectionComplete(hasActiveWifiConnection());
      } else if (hit == UpdatesR3::Hit::Back) {
        finish();
      }
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      onWifiSelectionComplete(hasActiveWifiConnection());
      return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) finish();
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
