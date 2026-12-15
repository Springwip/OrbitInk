// Field log J6 (beta.3 n° 24): the "drift" WallClock logged after an NTP sync was the length
// of the request (+3 s over 45 s with the chip 0 s off). The request time now comes off.
#include <WallClock.h>
#include <gtest/gtest.h>

TEST(WallClockNtp, RequestTimeIsNotDrift) {
  // Clock exact; the request took 2.6 s: the clock reads 3 s later than before the sync.
  EXPECT_EQ(WallClock::ntpCorrectionSeconds(1000000, 1000003, 2600), 0);
  // Clock 40 s behind, request 2.4 s.
  EXPECT_EQ(WallClock::ntpCorrectionSeconds(1000000, 1000042, 2400), 40);
  // Clock 30 s ahead (negative correction), request 1 s.
  EXPECT_EQ(WallClock::ntpCorrectionSeconds(1000000, 999971, 1000), -30);
  // No request time given (simulator): the old difference.
  EXPECT_EQ(WallClock::ntpCorrectionSeconds(1000000, 1000005, 0), 5);
}
