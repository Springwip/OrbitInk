#include "SyncCheckActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
TouchActionButtons::Layout touchActionLayout(const GfxRenderer& renderer) {
  auto& theme = UITheme::getInstance();
  const auto& metrics = theme.getMetrics();
  const Rect screen = theme.getScreenSafeArea(renderer, true, false);
  constexpr int buttonCount = 2;
  const int totalHeight = TouchActionButtons::kDefaultHeight * buttonCount + TouchActionButtons::kDefaultGap;
  const Rect container{screen.x + metrics.contentSidePadding,
                       screen.y + screen.height - metrics.verticalSpacing - totalHeight,
                       std::max(1, screen.width - metrics.contentSidePadding * 2), totalHeight};
  return TouchActionButtons::vertical(container, buttonCount);
}

const char* fileStateText(const SyncCheck::FileState state) {
  switch (state) {
    case SyncCheck::FileState::Absent:
      return tr(STR_SYNC_FILE_ABSENT);
    case SyncCheck::FileState::Intact:
      return tr(STR_SYNC_FILE_INTACT);
    case SyncCheck::FileState::Backup:
      return tr(STR_SYNC_FILE_BACKUP);
    case SyncCheck::FileState::Unreadable:
      return tr(STR_SYNC_FILE_UNREADABLE);
  }
  return "";
}

// Appends ", <count>" worded by `many` (a %u format) or `one` when count is 1; nothing for 0.
void appendCount(char* out, const size_t size, const StrId many, const StrId one, const uint32_t count) {
  if (!count) return;
  size_t used = strlen(out);
  if (used && used + 2 < size) {
    out[used++] = ',';
    out[used++] = ' ';
    out[used] = '\0';
  }
  if (count == 1) {
    snprintf(out + used, size - used, "%s", I18N.get(one));
  } else {
    snprintf(out + used, size - used, I18N.get(many), static_cast<unsigned>(count));
  }
}
}  // namespace

void SyncCheckActivity::onEnter() {
  Activity::onEnter();
  runStep(State::Checking);
}

// Shows the working screen, then checks or repairs on the main loop: small files and
// one directory listing, a few seconds at most on a large card.
void SyncCheckActivity::runStep(const State working) {
  {
    RenderLock lock(*this);
    state = working;
  }
  if (requestUpdateAndWait() != RequestUpdateResult::Rendered) {
    LOG_ERR("SYNCCHK", "Working screen not rendered; not touching the sync files");
  }
  SyncCheck::Report result;
  const bool ok = working == State::Repairing ? SyncCheck::repair(result) : SyncCheck::run(result);
  {
    RenderLock lock(*this);
    report = result;
    repaired = repaired || working == State::Repairing;
    state = ok ? State::Ready : State::Failed;
  }
  requestUpdate();
}

void SyncCheckActivity::loop() {
  if (state == State::Checking || state == State::Repairing) return;
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (!canRepair()) return;
  int x = 0;
  int y = 0;
  if (mappedInput.hasTouch() && mappedInput.wasScreenTouchDown(x, y)) {
    const int action = TouchActionButtons::indexAt(touchActionLayout(renderer), x, y);
    if (action == 0 || action == 1) mappedInput.suppressNextTouchTap();
    if (action == 0) runStep(State::Repairing);
    if (action == 1) finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) runStep(State::Repairing);
}

void SyncCheckActivity::render(RenderLock&&) {
  const int pageHeight = renderer.getScreenHeight();
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_SYNC_CHECK), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_SYNC_CHECK));
  }

  if (state == State::Checking || state == State::Repairing) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2,
                              state == State::Checking ? tr(STR_SYNC_CHECK_RUNNING) : tr(STR_SYNC_CHECK_REPAIRING));
    renderer.displayBuffer();
    return;
  }
  if (state == State::Failed) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, tr(STR_CLEAR_CACHE_FAILED), true, EpdFontFamily::BOLD);
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int left = metrics.contentSidePadding;
  const int right = renderer.getScreenWidth() - metrics.contentSidePadding;
  const int rowHeight = renderer.getLineHeight(UI_10_FONT_ID) * 2 + metrics.verticalSpacing;
  int y = header.y + header.height + metrics.verticalSpacing * 2;

  char line[96];
  if (repaired) {
    renderer.drawText(UI_10_FONT_ID, left, y, tr(STR_SYNC_CHECK_REPAIRED), true, EpdFontFamily::BOLD);
    y += renderer.getLineHeight(UI_10_FONT_ID) + metrics.verticalSpacing;
  }
  const uint32_t problems = report.problems();
  if (problems == 0) {
    snprintf(line, sizeof(line), "%s", tr(STR_SYNC_CHECK_OK));
  } else {
    snprintf(line, sizeof(line), tr(STR_SYNC_CHECK_PROBLEMS_FORMAT), static_cast<unsigned>(problems));
  }
  renderer.drawText(UI_12_FONT_ID, left, y, line, true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + metrics.verticalSpacing * 2;

  // One row per sync file: its name, then what the check found.
  const auto row = [&](const char* label, const char* value) {
    renderer.drawText(UI_10_FONT_ID, left, y, label, true, EpdFontFamily::BOLD);
    const int valueY = y + renderer.getLineHeight(UI_10_FONT_ID);
    renderer.drawText(UI_10_FONT_ID, left, valueY, renderer.truncatedText(UI_10_FONT_ID, value, right - left).c_str());
    y += rowHeight;
  };

  row(tr(STR_SYNC_CHECK_STATE), fileStateText(report.state));

  snprintf(line, sizeof(line), "%s", fileStateText(report.pending));
  if (report.pendingBooks)
    appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_BOOKS_FORMAT, StrId::STR_SYNC_CHECK_ONE_BOOK,
                report.pendingBooks);
  row(tr(STR_SYNC_CHECK_PENDING), line);

  snprintf(line, sizeof(line), "%s", fileStateText(report.ids));
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_BOOKS_FORMAT, StrId::STR_SYNC_CHECK_ONE_BOOK,
              report.idsEntries);
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_REMOVED_FORMAT, StrId::STR_SYNC_CHECK_ONE_REMOVED,
              report.idsStale);
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_DAMAGED_FORMAT, StrId::STR_SYNC_CHECK_ONE_DAMAGED,
              report.idsDamaged);
  row(tr(STR_SYNC_CHECK_INDEX), line);

  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(report.parked));
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_DAMAGED_FORMAT, StrId::STR_SYNC_CHECK_ONE_DAMAGED,
              report.parkedDamaged);
  row(tr(STR_SYNC_CHECK_PARKED), line);

  line[0] = '\0';
  if (report.bookRecords == 0) snprintf(line, sizeof(line), "0");
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_BOOKS_FORMAT, StrId::STR_SYNC_CHECK_ONE_BOOK,
              report.bookRecords);
  appendCount(line, sizeof(line), StrId::STR_SYNC_CHECK_UNREADABLE_FORMAT, StrId::STR_SYNC_CHECK_ONE_UNREADABLE,
              report.bookRecordsUnreadable);
  row(tr(STR_SYNC_CHECK_BOOKS), line);

  if (report.state == SyncCheck::FileState::Unreadable || report.pending == SyncCheck::FileState::Unreadable) {
    renderer.drawText(UI_10_FONT_ID, left, y, tr(STR_SYNC_CHECK_RESYNC_NOTE));
    y += renderer.getLineHeight(UI_10_FONT_ID);
  }

  if (canRepair()) {
    renderer.drawText(UI_10_FONT_ID, left, y, tr(STR_SYNC_CHECK_REPAIR_NOTE));
    if (mappedInput.hasTouch()) {
      const char* labels[] = {tr(STR_SYNC_CHECK_REPAIR), tr(STR_CANCEL)};
      TouchActionButtons::draw(renderer, touchActionLayout(renderer), labels, 0, -1, UI_10_FONT_ID);
    } else {
      const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), tr(STR_SYNC_CHECK_REPAIR), "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    }
    renderer.displayBuffer();
    return;
  }
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
