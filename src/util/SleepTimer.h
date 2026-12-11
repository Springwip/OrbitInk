#pragma once

#include <cstdint>

// Reading sleep timer (OrbitInk Next lot 4): put the reader to sleep after a chosen
// number of minutes, or when the current chapter ends, whatever the activity. Set from
// the reader drawer; kept in RAM only, so a sleep or restart turns it off. The main loop
// asks due() and sleeps as on the inactivity timeout.
namespace SleepTimer {
// Choices, stored as the drawer's raw option values.
constexpr uint8_t OFF = 0;
constexpr uint8_t END_OF_CHAPTER = 255;  // any other value: minutes
constexpr uint8_t CHOICES[] = {OFF, 15, 30, 45, 60, 90, END_OF_CHAPTER};

void set(uint8_t choice, uint32_t nowMs);
uint8_t choice();
// Whole minutes left (rounded up) for a minutes timer, 0 otherwise.
uint32_t minutesLeft(uint32_t nowMs);
// The reader turned past the end of a chapter: an end-of-chapter timer becomes due.
void chapterEnded();
// True once, when the timer fires; the timer is then off.
bool takeDue(uint32_t nowMs);
}  // namespace SleepTimer
