#pragma once
// Counts the scans' one-tick sleeps (yieldDuringScan) so tests can check they happen.
inline unsigned long delayCalls = 0;
inline void delay(unsigned long) { ++delayCalls; }
