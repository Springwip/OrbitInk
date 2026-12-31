#pragma once

#if ORBITINK_HW_TEST

#include <cstdint>

#include "activities/Activity.h"

// Checks of a real reader's hardware, in the diagnostic build only (ORBITINK_HW_TEST, the
// metalio_eink4plus-diag environment): the first screen after a cold start. Every result goes
// to the log under "HWT". Its texts are not translated, so that no other build carries them.
// Up/Down or a tap choose a test; a tap or Confirm goes to its next step; Home comes back to
// the list, then leaves for Home.
class HardwareTestActivity final : public Activity {
 public:
  HardwareTestActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("HardwareTest", renderer, mappedInput) {}
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;
  // Plugged in, the reader stays awake: asleep, it leaves the USB port and only its power key
  // brings it back.
  bool preventAutoSleep() override;

 private:
  static constexpr int NONE = -1;
  static constexpr int LINES = 16;

  void open(int test);
  void nextStep();
  void menuLoop(bool tapped, int y);
  void pollTest();
  void line(const char* format, ...) __attribute__((format(printf, 2, 3)));

  // Whole-screen patterns, drawn by render().
  void drawMenu();
  void drawGrays();
  void drawMargins();
  void drawGhosting();
  void drawTouch();
  void drawWhites();
  void drawGreySteps();
  void drawReference();
  void drawLines(const char* title);

  // Measurements, run from loop() with the screen to themselves.
  void measureRefreshes();
  void measureCard();
  void measureFlashDuringRefresh();
  void measurePsram();
  void measureProcessor();
  void readSensors();
  void readBus();
  void readMemory();

  int selected_ = 0;
  int test_ = NONE;
  int step_ = 0;
  int touchX_ = -1;
  int touchY_ = -1;
  uint32_t keyCount_[8] = {};
  unsigned long lastPollMs_ = 0;
  int lineCount_ = 0;
  char lines_[LINES][72] = {};
};

#endif
