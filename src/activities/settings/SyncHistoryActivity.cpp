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
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"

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
  auto tail = makeUniqueNoThrow<char[]>(TAIL_BYTES + 1);
  if (!entries || !tail) {
    LOG_ERR("SYNCH", "Not enough memory for the sync history");
    return;
  }
  HalFile file = Storage.open(SyncLog::PATH, O_RDONLY);
  if (!file) return;  // no sync yet
  const size_t size = file.size();
  const size_t start = size > TAIL_BYTES ? size - TAIL_BYTES : 0;
  file.seek(start);
  const int read = file.read(tail.get(), TAIL_BYTES);
  file.close();
  if (read <= 0) return;
  tail[read] = '\0';
  // Walk the lines backwards, newest first; a cut first line fails to parse and is skipped.
  char* end = tail.get() + read;
  while (end > tail.get() && count < MAX_ENTRIES) {
    if (*(end - 1) == '\n') *--end = '\0';
    char* lineStart = end;
    while (lineStart > tail.get() && *(lineStart - 1) != '\n') lineStart--;
    if (*lineStart && SyncLogEntry::parse(lineStart, entries[count])) count++;
    end = lineStart;
  }
  LOG_INF("SYNCH", "%d sync requests read", count);
}

void SyncHistoryActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finishAfterBackPress();
    return;
  }
  const int rows = std::max(count, 1);
  const auto scroll = [this, rows](int delta) {
    const int next = scrollListBy(topIndex, delta, visibleRows, rows);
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

void SyncHistoryActivity::provideRow(void* user, uint16_t index, fui::ListItem& item) {
  auto& self = *static_cast<SyncHistoryActivity*>(user);
  if (self.count == 0) {
    item.label = tr(STR_SYNC_HIST_EMPTY);
    item.subtitle = "";
    return;
  }
  const SyncLogEntry& entry = self.entries[index];
  snprintf(self.labelBuffer, sizeof(self.labelBuffer), "%s: %s", I18N.get(routeLabel(entry)), resultLabel(entry));
  item.label = self.labelBuffer;
  char when[32];
  if (entry.clockKnown()) {
    // The log is in UTC; show it in the reader's time zone, as the clock does.
    const time_t local = static_cast<time_t>(entry.utc) + (static_cast<int>(SETTINGS.clockUtcOffsetQ) - 48) * 15 * 60;
    struct tm parts{};
    gmtime_r(&local, &parts);
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &parts);
  } else {
    snprintf(when, sizeof(when), tr(STR_SYNC_HIST_UPTIME_FORMAT), static_cast<unsigned long>(entry.uptimeMs / 1000));
  }
  if (entry.http > 0) {
    snprintf(self.subtitleBuffer, sizeof(self.subtitleBuffer), "%s, HTTP %d", when, entry.http);
  } else {
    snprintf(self.subtitleBuffer, sizeof(self.subtitleBuffer), "%s", when);
  }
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
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware())
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_SYNC_HISTORY), false);
  else
    GUI.drawHeader(renderer, header, tr(STR_SYNC_HISTORY));
  renderUiApp(app, uiTarget);
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
