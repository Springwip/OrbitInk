#include "AlertActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "CrossPointState.h"
#include "components/UITheme.h"
#include "fontIds.h"

void AlertActivity::onEnter() {
  Activity::onEnter();
  title = APP_STATE.pendingAlertTitle;
  body = APP_STATE.pendingAlertBody;
  goHomeOnBack = APP_STATE.pendingAlertGoHomeOnBack.exchange(false, std::memory_order_relaxed);
  if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    LOG_ERR("ALERT", "Alert screen could not be rendered synchronously");
    requestUpdate();
  }
}

void AlertActivity::loop() {
  // The Metalio E-Ink 4 Plus has no Back key: Confirm and a tap close the message too.
  // Its press, since a screen can open this one on a press and leave the release behind.
  const bool confirmed = mappedInput.wasPressed(MappedInputManager::Button::Confirm);
  if (confirmed) mappedInput.suppressNextConfirmRelease();
  int x = 0;
  int y = 0;
  if (confirmed || mappedInput.wasReleased(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
    if (goHomeOnBack) {
      onGoHome();
    } else {
      finish();
    }
  }
}

void AlertActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int x = safe.x + metrics.contentSidePadding;
  const int contentWidth = safe.width - 2 * metrics.contentSidePadding;
  const auto lineHeight = renderer.getLineHeight(UI_10_FONT_ID);

  const Rect header = UITheme::getHeaderRect(renderer, metrics.headerHeight);
  GUI.drawHeader(renderer, header, title.c_str());

  int y = header.y + header.height + metrics.verticalSpacing;

  const int maxLines = std::max(0, std::min(10, (safe.y + safe.height - y) / lineHeight));
  auto bodyLines = renderer.wrappedText(UI_10_FONT_ID, body.c_str(), contentWidth, maxLines);
  for (const auto& line : bodyLines) {
    renderer.drawText(UI_10_FONT_ID, x, y, line.c_str());
    y += lineHeight;
  }

  const auto labels = mappedInput.mapLabels(
      goHomeOnBack ? mappedInput.withBackArrow(tr(STR_HOME)) : mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
}
