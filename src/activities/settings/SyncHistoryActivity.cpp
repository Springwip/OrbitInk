#include "SyncHistoryActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <SyncLog.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/MenuPage.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/LocalTime.h"

namespace fui = freeink::ui;
namespace {
// Read from the end of the log: 60 lines are ~5 KB.
constexpr size_t TAIL_BYTES = 8 * 1024;

struct RouteLabel {
  const char* method;  // nullptr: any
  const char* route;
  StrId label;
};
constexpr RouteLabel ROUTES[] = {
    {"GET", "/api/v1/progress/changes", StrId::STR_SYNC_HIST_PROGRESS_DOWN},
    {nullptr, "/api/v1/progress/batch", StrId::STR_SYNC_HIST_PROGRESS_UP},
    {"GET", "/syncs/progress/:document", StrId::STR_SYNC_HIST_BOOK_DOWN},
    {nullptr, "/syncs/progress", StrId::STR_SYNC_HIST_BOOK_UP},
    {nullptr, "/users/auth", StrId::STR_SYNC_HIST_SIGN_IN},
    {nullptr, "/users/create", StrId::STR_SYNC_HIST_ACCOUNT},
    {nullptr, "/api/v1/clippings", StrId::STR_SYNC_HIST_CLIPPINGS},
    {nullptr, "/api/v1/clippings/:document", StrId::STR_SYNC_HIST_CLIPPINGS},
    // Run summaries (StatsUploadActivity, ReadingSyncUpload): "sync" is the whole Sync Now run.
    {"STATS", "sync", StrId::STR_SYNC_HIST_STATS},
};

StrId routeLabel(const SyncLogEntry& entry) {
  for (const auto& r : ROUTES) {
    if (strcmp(entry.route, r.route) == 0 && (!r.method || strcmp(entry.method, r.method) == 0)) return r.label;
  }
  if (strncmp(entry.route, "/api/v1/stats/", 14) == 0) return StrId::STR_SYNC_HIST_STATS;
  return StrId::STR_SYNC_HIST_OTHER;
}

struct ResultLabel {
  const char* result;
  StrId label;
};
// The outcomes the sync clients write (StatsUploadClient, KOReaderSyncClient, SyncLog).
constexpr ResultLabel RESULTS[] = {
    {"ok", StrId::STR_SYNC_HIST_OK},
    {"complete", StrId::STR_SYNC_HIST_OK},
    {"connection-failed", StrId::STR_SYNC_HIST_NO_CONNECTION},
    {"authentication-failed", StrId::STR_SYNC_HIST_AUTH},
    {"unsupported", StrId::STR_SYNC_HIST_UNSUPPORTED},
    {"low-memory", StrId::STR_SYNC_HIST_LOW_MEMORY},
    {"skipped", StrId::STR_SYNC_HIST_SKIPPED},
    {"server-error", StrId::STR_SYNC_HIST_SERVER},
    {"no-remote-progress", StrId::STR_SYNC_HIST_NO_REMOTE},
    {"storage-error", StrId::STR_SYNC_HIST_STORAGE},
    {"no-credentials", StrId::STR_SYNC_HIST_NO_ACCOUNT},
    {"incomplete", StrId::STR_SYNC_HIST_INTERRUPTED},
    {"sync-stopped", StrId::STR_SYNC_HIST_INTERRUPTED},
};

bool endsWith(const char* text, const char* suffix) {
  const size_t n = strlen(text), m = strlen(suffix);
  return n >= m && strcmp(text + n - m, suffix) == 0;
}

const char* resultLabel(const SyncLogEntry& entry) {
  for (const auto& r : RESULTS) {
    if (strcmp(entry.result, r.result) == 0) return I18N.get(r.label);
  }
  // "book-incomplete", "totals-incomplete", "daily-incomplete"...: a run that stopped part-way.
  if (endsWith(entry.result, "-incomplete")) return I18N.get(StrId::STR_SYNC_HIST_INTERRUPTED);
  return I18N.get(StrId::STR_SYNC_HIST_INVALID);
}

// Nothing to do is not a failure: "skipped" and "nothing on the server" only inform.
enum class ResultKind { Done, Neutral, Error };
ResultKind resultKind(const SyncLogEntry& entry) {
  if (strcmp(entry.result, "ok") == 0 || strcmp(entry.result, "complete") == 0) return ResultKind::Done;
  if (strcmp(entry.result, "skipped") == 0 || strcmp(entry.result, "no-remote-progress") == 0)
    return ResultKind::Neutral;
  return ResultKind::Error;
}
}  // namespace

SyncHistoryActivity::SyncHistoryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("SyncHistory", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void SyncHistoryActivity::onEnter() {
  Activity::onEnter();
  load();
  applySharedUiTheme(app, uiTarget);
  app.setScreen(&SyncHistoryActivity::screen, this);
  requestUpdate();
}

void SyncHistoryActivity::onExit() {
  entries.reset();
  count = 0;
  Activity::onExit();
}

void SyncHistoryActivity::load() {
  count = 0;
  entries = makeUniqueNoThrow<SyncLogEntry[]>(MAX_ENTRIES);
  if (!entries) {
    LOG_ERR("SYNCH", "Not enough memory for the sync history");
    return;
  }
  count = std::max(0, SyncLog::readRecent(entries.get(), MAX_ENTRIES, TAIL_BYTES));
  LOG_INF("SYNCH", "%d sync requests read", count);
}

void SyncHistoryActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finishAfterBackPress();
    return;
  }
  const int rows = std::max(count, 1);
  const bool page = MenuPage::applies(renderer);
  if (page && count > 0 &&
      mappedInput.wasTapInRect(OrbitInkTokens::kMargin, MenuPage::contentTop(),
                               renderer.getScreenWidth() - 2 * OrbitInkTokens::kMargin,
                               listBottom - MenuPage::contentTop())) {
    activityManager.goToBookOrbitHub();
    return;
  }
  const auto scroll = [this, rows, page](int delta) {
    const int next = !page       ? scrollListBy(topIndex, delta, visibleRows, rows)
                     : delta < 0 ? previousTop
                                 : (topIndex + visibleRows < rows ? topIndex + visibleRows : topIndex);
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

// When it ran, then the server's answer: "Today at 14:28 · HTTP 200".
void SyncHistoryActivity::formatDetail(const SyncLogEntry& entry, const bool withResult) {
  char when[48];
  if (entry.clockKnown()) {
    // The log is in UTC; show it in the reader's time zone, as the clock does.
    const time_t local = static_cast<time_t>(entry.utc) + LocalTime::offsetSecondsAt(static_cast<time_t>(entry.utc));
    const time_t nowUtc = time(nullptr);
    const time_t now = nowUtc + LocalTime::offsetSecondsAt(nowUtc);
    constexpr time_t kDay = 24 * 60 * 60;
    struct tm parts{};
    gmtime_r(&local, &parts);
    char clock[8];
    strftime(clock, sizeof(clock), "%H:%M", &parts);
    const auto daysAgo = now / kDay - local / kDay;
    if (daysAgo == 0 || daysAgo == 1) {
      snprintf(when, sizeof(when), daysAgo == 0 ? tr(STR_HUB_TODAY_AT_FORMAT) : tr(STR_HUB_YESTERDAY_AT_FORMAT), clock);
    } else {
      strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &parts);
    }
  } else {
    snprintf(when, sizeof(when), tr(STR_SYNC_HIST_UPTIME_FORMAT), static_cast<unsigned long>(entry.uptimeMs / 1000));
  }
  size_t used =
      std::min<size_t>(snprintf(subtitleBuffer, sizeof(subtitleBuffer), "%s", when), sizeof(subtitleBuffer) - 1);
  if (withResult)
    used = std::min<size_t>(
        used + snprintf(subtitleBuffer + used, sizeof(subtitleBuffer) - used, " \xC2\xB7 %s", resultLabel(entry)),
        sizeof(subtitleBuffer) - 1);
  if (withResult && entry.http > 0)
    snprintf(subtitleBuffer + used, sizeof(subtitleBuffer) - used, " \xC2\xB7 HTTP %d", entry.http);
}

void SyncHistoryActivity::provideRow(void* user, uint16_t index, fui::ListItem& item) {
  auto& self = *static_cast<SyncHistoryActivity*>(user);
  if (self.count == 0) {
    item.label = tr(STR_SYNC_HIST_EMPTY);
    item.subtitle = "";
    return;
  }
  const SyncLogEntry& entry = self.entries[index];
  snprintf(self.labelBuffer, sizeof(self.labelBuffer), "%s%s %s", I18N.get(routeLabel(entry)), tr(STR_LABEL_COLON),
           resultLabel(entry));
  item.label = self.labelBuffer;
  self.formatDetail(entry, true);
  item.subtitle = self.subtitleBuffer;
}

void SyncHistoryActivity::screen(UiApp::ScreenType& screen, void* user) {
  auto& self = *static_cast<SyncHistoryActivity*>(user);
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
  fui::ListProps props;
  const int rows = std::max(self.count, 1);
  props.count = static_cast<uint16_t>(rows);
  props.rowProvider = &SyncHistoryActivity::provideRow;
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
  self.topIndex = scrollListBy(self.topIndex, 0, self.visibleRows, rows);
  props.topIndex = self.topIndex;
  screen.list(props);
}

void SyncHistoryActivity::render(RenderLock&&) {
  renderer.clearScreen();
  if (MenuPage::applies(renderer)) return renderPage();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware())
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_SYNC_HISTORY_TITLE), false);
  else
    GUI.drawHeader(renderer, header, tr(STR_SYNC_HISTORY_TITLE));
  renderUiApp(app, uiTarget);
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

// Interface v10: an icon and a state for the outcome, the request, then when it ran and, when
// it failed, why. A row opens the BookOrbit page, where the sync runs.
void SyncHistoryActivity::describe(const SyncLogEntry& entry, MenuPage::Row& row) {
  const ResultKind kind = resultKind(entry);
  formatDetail(entry, kind != ResultKind::Done);
  row.label = I18N.get(routeLabel(entry));
  row.detail = subtitleBuffer;
  row.value = kind == ResultKind::Done    ? tr(STR_SYNC_HIST_DONE)
              : kind == ResultKind::Error ? tr(STR_SYNC_HIST_ERROR)
                                          : nullptr;
  const bool bookProgress = strncmp(entry.route, "/syncs/progress", 15) == 0;
  row.icon = kind == ResultKind::Done    ? (bookProgress ? &ORBITINK_ICON(sync) : &ORBITINK_ICON(check))
             : kind == ResultKind::Error ? &ORBITINK_ICON(warning)
                                         : &ORBITINK_ICON(info);
  row.strongValue = false;
}

// The whole rows that fit in `room` from `first`.
int SyncHistoryActivity::pageRows(const int first, int room) {
  int rows = 0;
  while (first + rows < count) {
    MenuPage::Row row;
    describe(entries[first + rows], row);
    room -= MenuPage::detailRowHeight(renderer, row);
    if (room < 0) break;
    ++rows;
  }
  return std::max(1, rows);
}

void SyncHistoryActivity::renderPage() {
  MenuPage::drawHeader(renderer, tr(STR_SYNC_HISTORY_TITLE));
  const int width = renderer.getScreenWidth() - 2 * OrbitInkTokens::kMargin;
  const int top = MenuPage::contentTop();
  const int room = renderer.getScreenHeight() - OrbitInkTokens::r3(8) - top;
  topIndex = std::clamp(topIndex, 0, std::max(0, count - 1));
  visibleRows = pageRows(topIndex, room);
  previousTop = topIndex;
  while (previousTop > 0 && pageRows(previousTop - 1, room) > topIndex - previousTop) --previousTop;
  if (count == 0) {
    OrbitInkUi::drawText(renderer, UI_12_FONT_ID, Rect{OrbitInkTokens::kMargin, top, width, 77},
                         top + OrbitInkTokens::r3(34), tr(STR_SYNC_HIST_EMPTY));
  }
  int y = top;
  for (int i = topIndex; i < std::min(count, topIndex + visibleRows); i++) {
    MenuPage::Row row;
    describe(entries[i], row);
    const int height = MenuPage::detailRowHeight(renderer, row);
    MenuPage::drawRow(renderer, Rect{OrbitInkTokens::kMargin, y, width, height}, row);
    y += height;
  }
  listBottom = y;
  if (visibleRows < count) {
    MenuPage::List list;
    list.count = count;
    list.top = top;
    list.bottom = top + visibleRows * MenuPage::rowHeight();
    MenuPage::drawRail(renderer, list, topIndex);
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
