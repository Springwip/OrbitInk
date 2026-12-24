#include "BookOrbitHomeText.h"

#include <I18n.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "reading/ReadingStatsUtils.h"

namespace BookOrbitHomeText {

void copyInitial(const char* initials, const int index, char* out, const size_t outSize) {
  const auto* cursor = reinterpret_cast<const unsigned char*>(initials);
  for (int i = 0; i < index; i++) utf8NextCodepoint(&cursor);
  const auto* start = cursor;
  utf8NextCodepoint(&cursor);
  const size_t length = std::min(static_cast<size_t>(cursor - start), outSize - 1);
  memcpy(out, start, length);
  out[length] = '\0';
}

void copyToken(const char* list, int index, char* out, const size_t outSize) {
  while (index > 0 && *list != '\0') {
    if (*list++ == ',') index--;
  }
  size_t length = 0;
  while (list[length] != '\0' && list[length] != ',' && length + 1 < outSize) {
    out[length] = list[length];
    length++;
  }
  out[length] = '\0';
}

void formatHours(const uint32_t hours, char* out, const size_t outSize) {
  snprintf(out, outSize, "%lu h", static_cast<unsigned long>(hours));
}

void formatCount(const uint32_t value, char* out, const size_t outSize) {
  snprintf(out, outSize, "%lu", static_cast<unsigned long>(value));
}

void formatPercent(const float percent, char* out, const size_t outSize) {
  snprintf(out, outSize, "%d\xC2\xA0%%", RecentBookProgress::shownPercent(percent));
}

void formatLongDate(const ReadingStatsDate& date, char* out, const size_t outSize) {
  static constexpr StrId kWeekdays[] = {
      StrId::STR_WEEKDAY_MONDAY, StrId::STR_WEEKDAY_TUESDAY,  StrId::STR_WEEKDAY_WEDNESDAY, StrId::STR_WEEKDAY_THURSDAY,
      StrId::STR_WEEKDAY_FRIDAY, StrId::STR_WEEKDAY_SATURDAY, StrId::STR_WEEKDAY_SUNDAY};
  static constexpr StrId kMonths[] = {StrId::STR_MONTH_JAN, StrId::STR_MONTH_FEB, StrId::STR_MONTH_MAR,
                                      StrId::STR_MONTH_APR, StrId::STR_MONTH_MAY, StrId::STR_MONTH_JUN,
                                      StrId::STR_MONTH_JUL, StrId::STR_MONTH_AUG, StrId::STR_MONTH_SEP,
                                      StrId::STR_MONTH_OCT, StrId::STR_MONTH_NOV, StrId::STR_MONTH_DEC};
  const uint8_t month = date.month >= 1 && date.month <= 12 ? date.month : 1;
  snprintf(out, outSize, "%s %u %s", I18N.get(kWeekdays[readingStatsDayOfWeekIndex(date) % 7]),
           static_cast<unsigned>(date.day), I18N.get(kMonths[month - 1]));
}

void formatShortDate(const ReadingStatsDate& date, char* out, const size_t outSize) {
  static constexpr StrId kMonths[] = {
      StrId::STR_MONTH_JAN_SHORT, StrId::STR_MONTH_FEB_SHORT, StrId::STR_MONTH_MAR_SHORT, StrId::STR_MONTH_APR_SHORT,
      StrId::STR_MONTH_MAY_SHORT, StrId::STR_MONTH_JUN_SHORT, StrId::STR_MONTH_JUL_SHORT, StrId::STR_MONTH_AUG_SHORT,
      StrId::STR_MONTH_SEP_SHORT, StrId::STR_MONTH_OCT_SHORT, StrId::STR_MONTH_NOV_SHORT, StrId::STR_MONTH_DEC_SHORT};
  const uint8_t month = date.month >= 1 && date.month <= 12 ? date.month : 1;
  snprintf(out, outSize, "%u %s", static_cast<unsigned>(date.day), I18N.get(kMonths[month - 1]));
}

const char* bookTitle(const RecentBook& book) { return book.title.empty() ? book.path.c_str() : book.title.c_str(); }

void copyLastSevenInitials(const int todayOfWeek, char* out, const size_t outSize) {
  const char* initials = tr(STR_HOME_WEEKDAY_INITIALS);
  size_t used = 0;
  for (int i = 0; i < 7; i++) {
    char initial[5];
    copyInitial(initials, (todayOfWeek + 1 + i) % 7, initial, sizeof(initial));
    const size_t length = strlen(initial);
    if (used + length >= outSize) break;
    memcpy(out + used, initial, length);
    used += length;
  }
  out[used] = '\0';
}

StrId shelfKindName(const BookOrbitHomeShelfKind kind) {
  switch (kind) {
    case BookOrbitHomeShelfKind::DISCOVER:
      break;
    case BookOrbitHomeShelfKind::RECENTLY_ADDED:
      return StrId::STR_HOME_RECENTLY_ADDED;
    case BookOrbitHomeShelfKind::WANT_TO_READ:
      return StrId::STR_BOOKORBIT_WANT_TO_READ;
    case BookOrbitHomeShelfKind::COLLECTION:
      return StrId::STR_HOME_COLLECTION;
    case BookOrbitHomeShelfKind::SMART_SCOPE:
      return StrId::STR_HOME_SMART_SCOPE;
    case BookOrbitHomeShelfKind::UP_NEXT_IN_SERIES:
      return StrId::STR_BOOKORBIT_UP_NEXT_IN_SERIES;
  }
  return StrId::STR_HOME_DISCOVER;
}

const char* shelfTitle(const BookOrbitHomeShelfSource& source) {
  // The server names every collection and SmartScope; its id stands in for a name lost.
  if (isNamedHomeShelfKind(source.kind)) return source.name[0] != '\0' ? source.name : source.id;
  return I18N.get(shelfKindName(source.kind));
}

void formatPageName(const BookOrbitHomePages::Config& config, const int page, char* out, const size_t outSize) {
  using BookOrbitHomePages::Template;
  if (page <= 0 || page >= config.pageCount) {
    snprintf(out, outSize, "%s", tr(STR_HOME));
    return;
  }
  const BookOrbitHomePages::PageEntry& entry = config.pages[page];
  if (entry.name[0] != '\0') {
    snprintf(out, outSize, "%s", entry.name);
  } else if (entry.origin == Template::Library) {
    snprintf(out, outSize, "%s", tr(STR_LIBRARY));
  } else if (entry.origin == Template::Stats) {
    snprintf(out, outSize, "%s", tr(STR_HOME_STATS));
  } else {
    snprintf(out, outSize, tr(STR_HOME_PAGE_NUMBER_FORMAT), page + 1);
  }
}

void copyUppercase(const char* text, char* out, const size_t outSize) {
  if (outSize == 0) return;
  size_t o = 0;
  const auto* p = reinterpret_cast<const unsigned char*>(text != nullptr ? text : "");
  while (*p != '\0' && o + 1 < outSize) {
    unsigned char c = *p;
    if (c >= 'a' && c <= 'z') {
      out[o++] = static_cast<char>(c - 'a' + 'A');
      ++p;
      continue;
    }
    // Latin-1 small letters U+00E0-U+00FE (not U+00F7 ÷) are C3 A0-BE; their capitals C3 80-9E.
    if (c == 0xC3 && p[1] >= 0xA0 && p[1] <= 0xBE && p[1] != 0xB7 && o + 2 < outSize) {
      out[o++] = static_cast<char>(c);
      out[o++] = static_cast<char>(p[1] - 0x20);
      p += 2;
      continue;
    }
    if (c == 0xC5 && p[1] == 0x93 && o + 2 < outSize) {  // œ -> Œ
      out[o++] = static_cast<char>(c);
      out[o++] = static_cast<char>(0x92);
      p += 2;
      continue;
    }
    // Copy any other character whole, so a sequence is never cut.
    size_t length = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
    if (o + length >= outSize) break;
    for (size_t i = 0; i < length && *p != '\0'; ++i) out[o++] = static_cast<char>(*p++);
  }
  out[o] = '\0';
}

}  // namespace BookOrbitHomeText
