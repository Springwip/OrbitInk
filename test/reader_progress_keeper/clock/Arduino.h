#pragma once

// The test drives the save debouncer's clock.
inline unsigned long fakeNowMs = 0;
inline unsigned long millis() { return fakeNowMs; }
