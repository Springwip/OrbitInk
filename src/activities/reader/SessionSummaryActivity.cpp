#include "SessionSummaryActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "MappedInputManager.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "reading/BookReadingStats.h"

void SessionSummaryActivity::onEnter() {
  Activity::onEnter();
  armed = false;
  requestUpdate();
}

void SessionSummaryActivity::loop() {
  if (!armed) {
    // Wait until every button is up, so the press that closed the book stays with it.
    if (!mappedInput.hasPendingActivity()) armed = true;
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasAnyReleased() || (mappedInput.hasTouch() && mappedInput.wasScreenTapped(x, y))) {
    if (mappedInput.hasTouch()) mappedInput.suppressNextTouchTap();
    finish();
  }
}

void SessionSummaryActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  GUI.drawHeader(renderer, header, tr(STR_SESSION_SUMMARY));

  const int left = screen.x + metrics.contentSidePadding;
  const int right = screen.x + screen.width - metrics.contentSidePadding;
  const int width = right - left;
  int y = header.y + header.height + metrics.verticalSpacing * 2;

  // The book's title on up to two lines.
  const int titleLine = renderer.getLineHeight(UI_12_FONT_ID);
  for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, data.title, width, 2, EpdFontFamily::BOLD)) {
    renderer.drawText(UI_12_FONT_ID, left, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += titleLine;
  }
  y += metrics.verticalSpacing * 2;

  // Label at the left, value at the right, a rule under each row.
  const int rowHeight = std::max(renderer.getLineHeight(UI_12_FONT_ID) + metrics.verticalSpacing * 2, 56);
  const auto row = [&](const char* label, const char* value) {
    const int textY = y + (rowHeight - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
    const int valueWidth = renderer.getTextWidth(UI_12_FONT_ID, value, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, left, textY,
                      renderer.truncatedText(UI_10_FONT_ID, label, std::max(1, width - valueWidth - 16)).c_str());
    const int valueY = y + (rowHeight - renderer.getLineHeight(UI_12_FONT_ID)) / 2;
    renderer.drawText(UI_12_FONT_ID, right - valueWidth, valueY, value, true, EpdFontFamily::BOLD);
    y += rowHeight;
    renderer.drawLine(left, y - 1, right, y - 1, true);
  };

  char value[48];
  BookReadingStats::formatDuration(data.seconds, value, sizeof(value));
  row(tr(STR_SESSION_READING_TIME), value);

  snprintf(value, sizeof(value), "%lu", static_cast<unsigned long>(data.pages));
  row(tr(STR_SESSION_PAGES_READ), value);

  if (data.endPercentX10 >= 0) {
    char from[12];
    char to[12];
    SessionSummary::formatPercent(data.startPercentX10 >= 0 ? data.startPercentX10 : data.endPercentX10, from,
                                  sizeof(from));
    SessionSummary::formatPercent(data.endPercentX10, to, sizeof(to));
    snprintf(value, sizeof(value), tr(STR_SESSION_PROGRESS_FORMAT), from, to);
    row(tr(STR_SESSION_PROGRESS), value);
  }

  if (data.finished) {
    row(tr(STR_SESSION_BOOK), tr(STR_BOOKORBIT_STATUS_FINISHED));
  } else if (data.timeLeftSeconds > 0) {
    BookReadingStats::formatDuration(data.timeLeftSeconds, value, sizeof(value));
    row(tr(STR_SESSION_TIME_LEFT), value);
  }

  // Touch readers hide the button hints: say how to close it under the rows.
  if (mappedInput.hasTouchHardware()) {
    y += metrics.verticalSpacing * 3;
    for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, tr(STR_SESSION_CLOSE_HINT), width, 2)) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
      y += renderer.getLineHeight(UI_10_FONT_ID);
    }
  }
  const auto labels = mappedInput.mapLabels("", tr(STR_OK), "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
