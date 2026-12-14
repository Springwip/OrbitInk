#pragma once

#include <FreeInkUIGfxRenderer.h>
#include <I18n.h>

#include <atomic>
#include <cstdint>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// A compact time editor for the frontlight schedule. It stores the same
// minute-of-day values as the schedule engine and follows Settings' clock format:
// hour and minutes fields in 24-hour mode, plus an AM/PM field in 12-hour mode.
class FrontlightTimePickerActivity final : public Activity {
 public:
  FrontlightTimePickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, StrId titleId,
                               uint16_t initialTimeOfDay);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
#ifdef SIMULATOR
  friend struct ScreenCalibrationSmokeTest;
#endif
  enum class Field : uint8_t { Hour, Minute, Period, Count };

  StrId titleId;
  uint16_t initialTimeOfDay;
  uint8_t hour = 12;  // 0-23 in both formats
  uint8_t minute = 0;
  bool use24h = true;
  Field activeField = Field::Hour;
  ButtonNavigator buttonNavigator;
  freeink::ui::InteractionBuffer<48> keyboardInteractions;
  freeink::ui::TouchHoldRouter keyboardTouchRouter;
  std::atomic<bool> keyboardInteractionsReady{false};
  uint8_t numericEntry = 0;
  uint8_t numericEntryDigits = 0;

  int fieldCount() const { return use24h ? 2 : 3; }
  uint8_t hour12() const { return hour % 12 == 0 ? 12 : hour % 12; }
  bool isPm() const { return hour >= 12; }
  void setHour12(uint8_t value) { hour = static_cast<uint8_t>(value % 12 + (isPm() ? 12 : 0)); }
  void adjustActiveField(int delta);
  void selectNextField(int delta);
  void complete();
  bool selectFieldAt(int x, int y, bool togglePeriod);
  void clearNumericEntry();
  void enterDigit(uint8_t digit);
  void handleKeyboardValue(int16_t value);
};
