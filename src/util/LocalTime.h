#pragma once

#include <cstdint>
#include <ctime>

// Local time for the clock, statistics and dates shown to the reader (beta.3 n° 7).
//
// SETTINGS.clockTimeZone picks a zone with its summer-time rule (lib/ClockZone); 0 keeps the
// fixed offset typed by the user. SETTINGS.clockUtcOffsetQ stays the offset in force *now*,
// which every caller already reads: with a zone, refresh() rewrites it from the rule, so the
// clock changes hour by itself on the night of the change.
namespace LocalTime {

// Main task: boot (once the clock is trusted), every 30 s from the loop, and after the zone
// setting changes. Does nothing with the manual zone or while the clock is not plausible.
void refresh();
void serviceLoop();

// Biased quarter hours (48 = UTC) at a past or future UTC instant: a sync log entry from
// last summer shows in summer time even when read in winter.
uint8_t offsetQAt(time_t utcSeconds);
// Seconds to add to `utcSeconds` to get local time at that instant.
time_t offsetSecondsAt(time_t utcSeconds);

}  // namespace LocalTime
