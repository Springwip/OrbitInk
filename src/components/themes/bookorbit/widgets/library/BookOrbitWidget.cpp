// The BookOrbit account: when it last synced, and a sync on Confirm. Without an account,
// a way into the Library.
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

#include "AppCapabilities.h"
#include "CrossPointSettings.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkUi.h"
#include "components/UiAppHelpers.h"
#include "components/icons/bookOrbitHomeIconSet.h"
#include "components/themes/bookorbit/BookOrbitHomeModel.h"
#include "components/themes/bookorbit/BookOrbitHomeText.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidget.h"
#include "components/themes/bookorbit/widgets/BookOrbitHomeWidgetRegistry.h"
#include "fontIds.h"
#include "network/WifiUtils.h"
#include "util/LocalTime.h"

namespace {
using Action = BookOrbitHomeStops::Action;
using Size = BookOrbitHomeSize;
using BookOrbitHomeLayout::kPad;
using BookOrbitHomeLayout::kRingOutset;
using BookOrbitHomeLayout::kTileRadius;
using BookOrbitHomeText::copyInitial;
using BookOrbitHomeText::formatCount;

// How long ago the snapshot was fetched: empty when the clock was not set, or set back.
void formatSyncAge(const BookOrbitHomeSnapshot& snapshot, char* out, const size_t outSize) {
  out[0] = '\0';
  const time_t now = time(nullptr);
  if (snapshot.generatedAt == 0 || now < static_cast<time_t>(snapshot.generatedAt)) return;
  const uint32_t minutes = static_cast<uint32_t>(now - snapshot.generatedAt) / 60u;
  if (minutes < 60) {
    snprintf(out, outSize, "%lu min", static_cast<unsigned long>(minutes));
  } else if (minutes < 48u * 60u) {
    BookOrbitHomeText::formatHours(minutes / 60u, out, outSize);
  } else {
    char dayInitial[5];
    copyInitial(tr(STR_HOME_DAYS), 0, dayInitial, sizeof(dayInitial));
    snprintf(out, outSize, "%lu %s", static_cast<unsigned long>(minutes / (24u * 60u)), dayInitial);
  }
}

void drawSyncAge(const BookOrbitHomePageContext& context, const Rect& tile) {
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeSnapshot* snapshot = context.model.snapshot.get();
  const int y = tile.y + ORBITINK_UI_PX(37);
  if (!snapshot) {
    tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, y, tr(STR_HOME_NOT_SYNCED), tile.width - 2 * kPad);
    return;
  }
  char age[16];
  formatSyncAge(*snapshot, age, sizeof(age));
  if (age[0] == '\0') return;
  char text[32];
  snprintf(text, sizeof(text), tr(STR_HOME_SYNCED_AGO_FORMAT), age);
  tiles.drawFitted(UI_12_FONT_ID, tile.x + kPad, y - 2, text, tile.width - 2 * kPad, true);
}

// R3 01-home's foot (24, 630): a status icon and one quiet line, "Last sync · Today, 13:58"
// (the day instead when it was not today), "Offline · last sync 13:58" while Wi-Fi is off,
// or what is missing. Not a button: the heading's sync action is (R3 hit map).
// The sync line's icon and text (R3 01-home): no account yet, never synced, or when.
const freeink::Icon* formatSyncLine(const BookOrbitHomePageContext& context, char* text, const size_t textSize) {
  const BookOrbitHomeModel& model = context.model;
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
#if CROSSINK_DEVICE_METALIO_EINK4PLUS
  const bool online = hasActiveStationWifiConnection();
#else
  // The A4 joins Wi-Fi only for a sync or a download, so being offline is its normal
  // state, not news: the line just says when the last sync was (as its status bar shows
  // no Wi-Fi icon).
  const bool online = true;
#endif
  const freeink::Icon* icon = &ORBITINK_ICON(success);
  if (!model.hasAccount) {
    icon = &ORBITINK_ICON(info);
    snprintf(text, textSize, "%s", tr(STR_HOME_NO_ACCOUNT_LINE));
  } else if (!snapshot || snapshot->generatedAt == 0) {
    icon = online ? &ORBITINK_ICON(info) : &ORBITINK_ICON(wifi_off);
    snprintf(text, textSize, "%s", tr(STR_HOME_NOT_SYNCED));
  } else {
    // The system clock runs in UTC: shift both instants by the clock's UTC offset setting
    // (quarter-hours biased by 48), as the status bar does, before splitting them.
    const time_t at = static_cast<time_t>(snapshot->generatedAt) +
                      LocalTime::offsetSecondsAt(static_cast<time_t>(snapshot->generatedAt));
    const time_t now = time(nullptr) + LocalTime::offsetSecondsAt(time(nullptr));
    struct tm when = {};
    struct tm today = {};
    gmtime_r(&at, &when);
    gmtime_r(&now, &today);
    char clock[8];
    snprintf(clock, sizeof(clock), "%02d:%02d", when.tm_hour, when.tm_min);
    char moment[32];
    const bool sameDay = when.tm_year == today.tm_year && when.tm_yday == today.tm_yday;
    if (sameDay) {
      snprintf(moment, sizeof(moment), online ? tr(STR_HOME_TODAY_AT_FORMAT) : "%s", clock);
    } else {
      char age[24];
      formatSyncAge(*snapshot, age, sizeof(age));
      snprintf(moment, sizeof(moment), tr(STR_HOME_SYNCED_AGO_FORMAT), age);
    }
    if (online) {
      snprintf(text, textSize, tr(STR_HOME_LAST_SYNC_FORMAT), moment);
    } else {
      icon = &ORBITINK_ICON(wifi_off);
      snprintf(text, textSize, tr(STR_HOME_OFFLINE_SYNC_FORMAT), moment);
    }
  }
  return icon;
}

void drawSyncLine(const BookOrbitHomePageContext& context, const Rect& tile) {
  using OrbitInkTokens::r3;
  char text[80];
  const freeink::Icon* icon = formatSyncLine(context, text, sizeof(text));
  const GfxRenderer& renderer = context.renderer;
  const int dy = tile.y - r3(622);
  drawLucideIcon(renderer, *icon, tile.x, dy + r3(635));
  const int textX = tile.x + r3(60) - r3(24);
  OrbitInkUi::drawText(renderer, UI_10_FONT_ID, Rect{textX, dy + r3(630), tile.x + tile.width - textX, r3(39)},
                       dy + r3(655), text);
}

// The book-first Home's last line (Layout::Focus), over the navigation bar: a rule, then a
// small status icon, the BookOrbit account's state ("BookOrbit account: none connected", or
// the sync line's "Last sync · Today, 13:58") and a chevron, since the line is a button: it
// syncs now, or opens BookOrbit to set an account up.
void drawAccountLine(const BookOrbitHomePageContext& context, const Rect& tile) {
  using OrbitInkTokens::r3;
  const GfxRenderer& renderer = context.renderer;
  renderer.fillRect(tile.x, tile.y, tile.width, BookOrbitHomeLayout::kRuleWidth);
  char text[80];
  const freeink::Icon* icon = formatSyncLine(context, text, sizeof(text));
  if (!context.model.hasAccount) snprintf(text, sizeof(text), "%s", tr(STR_HOME_ACCOUNT_NONE));
  const freeink::Icon& small = icon == &ORBITINK_ICON(success)    ? ORBITINK_SMALL_ICON(success)
                               : icon == &ORBITINK_ICON(wifi_off) ? ORBITINK_SMALL_ICON(wifi_off)
                                                                  : ORBITINK_SMALL_ICON(info);
  const freeink::Icon& chevron = ORBITINK_SMALL_ICON(chevron_right);
  const int middle = tile.y + (tile.height + BookOrbitHomeLayout::kRuleWidth) / 2;
  drawLucideIcon(renderer, small, tile.x + r3(4), middle - small.h / 2);
  const int x = tile.x + r3(4) + small.w + r3(10);
  // The body font, or the small one when the line would not fit (the Metalio's larger fonts).
  const int width = tile.x + tile.width - chevron.w - r3(12) - x;
  const int font = renderer.getTextWidth(UI_10_FONT_ID, text) <= width ? UI_10_FONT_ID : SMALL_FONT_ID;
  OrbitInkUi::drawText(renderer, font, Rect{x, tile.y, width, tile.height},
                       middle + renderer.getFontAscenderSize(font) * 2 / 5, text);
  drawLucideIcon(renderer, chevron, tile.x + tile.width - chevron.w, middle - chevron.h / 2);
}

class BookOrbitWidget final : public BookOrbitHomeWidget {
 public:
  void draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const override;
  void addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                BookOrbitHomeStops& stops) const override;
};

void BookOrbitWidget::draw(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at) const {
  const Rect& tile = at.rect;
  const BookOrbitHomeTiles& tiles = context.tiles;
  const BookOrbitHomeModel& model = context.model;
  const Size size = at.size();
  if (at.focus) {
    if (tile.height > 0) drawAccountLine(context, tile);
    return;
  }
  if (at.editorial && size != Size::S1x1) return drawSyncLine(context, tile);
  if (!model.hasAccount) {
    if (size == Size::S1x1) return tiles.drawCell(tile, &HOME_ICON(books), nullptr, nullptr, tr(STR_LIBRARY));
    tiles.drawTileHeader(tile, tr(STR_LIBRARY), &HOME_ICON(books));
    tiles.drawTileFooter(tile, tr(STR_BROWSE));
    return;
  }
  const BookOrbitHomeSnapshot* snapshot = model.snapshot.get();
  if (size == Size::S1x1) {
    char age[16] = "-";
    if (snapshot) formatSyncAge(*snapshot, age, sizeof(age));
    return tiles.drawCell(tile, &HOME_ICON(refresh), age[0] != '\0' ? age : "-", nullptr, tr(STR_BOOKORBIT));
  }
  tiles.drawTileHeader(tile, tr(STR_BOOKORBIT), &HOME_ICON(refresh));
  drawSyncAge(context, tile);
  tiles.drawTileFooter(tile, tr(STR_HOME_SYNC_NOW));
  if (!snapshot || snapshot->displayName[0] == '\0') return;
  switch (size) {
    case Size::S1x1:
    case Size::S2x1:
      return;
    case Size::S4x1:
      tiles.drawRightAligned(UI_10_FONT_ID, tile.x + tile.width - kPad, tile.y + ORBITINK_UI_PX(37),
                             snapshot->displayName);
      return;
    case Size::S2x2:
    case Size::S4x2:
      break;
  }
  tiles.drawFitted(UI_10_FONT_ID, tile.x + kPad, tile.y + ORBITINK_UI_PX(68), snapshot->displayName,
                   tile.width - 2 * kPad);
  if (size != Size::S4x2) return;
  char books[12] = "-";
  if (snapshot->totalBooks >= 0) formatCount(static_cast<uint32_t>(snapshot->totalBooks), books, sizeof(books));
  char reading[12] = "-";
  if (snapshot->continueTotal >= 0)
    formatCount(static_cast<uint32_t>(snapshot->continueTotal), reading, sizeof(reading));
  const char* values[] = {books, reading};
  const char* labels[] = {BookOrbitHomeTiles::booksUnit(snapshot->totalBooks), tr(STR_HOME_READING)};
  const int valueY = tile.y + ORBITINK_UI_PX(110);
  tiles.drawMetricColumns(tile, valueY, valueY, valueY + 50, values, labels, 2);
}

void BookOrbitWidget::addStops(const BookOrbitHomePageContext& context, const BookOrbitHomeTile& at,
                               BookOrbitHomeStops& stops) const {
  if (at.focus) {
    if (at.rect.height > 0) {
      stops.add(at.rect, 0, 0, context.model.hasAccount ? Action::Refresh : Action::OpenCatalog);
    }
    return;
  }
  // R3: the sync line is information; the heading's sync action is the button.
  if (at.editorial) return;
  stops.add(at.rect, kTileRadius, kRingOutset, context.model.hasAccount ? Action::Refresh : Action::OpenLibrary);
}

}  // namespace

const BookOrbitHomeWidget& BookOrbitHomeWidgets::bookOrbit() {
  static constexpr BookOrbitWidget kWidget;
  return kWidget;
}
