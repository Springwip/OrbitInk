#pragma once

#include <BookOrbitHomeShelfSource.h>
#include <I18nKeys.h>

#include <cstddef>
#include <cstdint>

#include "BookOrbitHomePagesStore.h"

struct ReadingStatsDate;
struct RecentBook;

// Text the BookOrbit Home's pages share, cut from translated strings or formatted into
// caller buffers.
namespace BookOrbitHomeText {

// Copies the index-th character of a translated initials string: "LMMJVSD" holds one
// character per weekday, and some languages need more than one byte for them.
void copyInitial(const char* initials, int index, char* out, size_t outSize);

// Copies the index-th comma-separated token of a translated list.
void copyToken(const char* list, int index, char* out, size_t outSize);

void formatHours(uint32_t hours, char* out, size_t outSize);
void formatCount(uint32_t value, char* out, size_t outSize);
// A percentage rounded to the unit, "42 %" with a no-break space.
void formatPercent(float percent, char* out, size_t outSize);

// "Wednesday 23 December", as the sleep screen's agenda writes it.
void formatLongDate(const ReadingStatsDate& date, char* out, size_t outSize);
// "23 Dec".
void formatShortDate(const ReadingStatsDate& date, char* out, size_t outSize);

// The book's title, or its path when it has none.
const char* bookTitle(const RecentBook& book);

// The last seven days' weekday initials, oldest first, ending on today's weekday
// (0 Monday to 6 Sunday).
void copyLastSevenInitials(int todayOfWeek, char* out, size_t outSize);

// What a kind of shelf is called. A collection or SmartScope shelf is titled by its name.
StrId shelfKindName(BookOrbitHomeShelfKind kind);

// A shelf's title: a collection or SmartScope goes by its own name.
const char* shelfTitle(const BookOrbitHomeShelfSource& source);

// A page's name as its title shows it: Home's, its own, or its template's (Library,
// Statistics, or "Page" and its number).
void formatPageName(const BookOrbitHomePages::Config& config, int page, char* out, size_t outSize);

// text in capitals, for the design system's overlines ("THIS WEEK", "SÉRIE"): ASCII and
// Latin-1 letters, and œ. Anything else is copied as it is.
void copyUppercase(const char* text, char* out, size_t outSize);

}  // namespace BookOrbitHomeText
