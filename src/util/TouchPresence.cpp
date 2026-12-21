#include "TouchPresence.h"

#include <Arduino.h>
#include <HalGPIO.h>
#include <I18n.h>
#include <Logging.h>

#include <cstdlib>

#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "activities/util/ConfirmationActivity.h"

extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;

namespace TouchPresence {
namespace {

#if defined(SIMULATOR) && ORBITINK_DEVICE_METALIO_EINK4PLUS
// The simulator always has its touch: ORBITINK_SIM_TOUCH_MISSING=1 plays a controller that
// never answers, =retry one that answers the second detection.
constexpr bool kApplies = true;
bool firstDetection() { return getenv("ORBITINK_SIM_TOUCH_MISSING") == nullptr; }
bool secondDetection() {
  const char* missing = getenv("ORBITINK_SIM_TOUCH_MISSING");
  return missing && missing[0] == 'r';
}
unsigned chipId() { return 0x64; }
#elif !defined(SIMULATOR) && FREEINK_DEVICE_METALIO_EINK4_PLUS
constexpr bool kApplies = true;
// The SDK polls the controller whether it answered or not: the chip ID tells.
bool firstDetection() { return gpio.hasTouch() && gpio.touchChipId() != 0; }
bool secondDetection() { return gpio.retryTouch(); }
unsigned chipId() { return gpio.touchChipId(); }
#else
constexpr bool kApplies = false;
bool firstDetection() { return true; }
bool secondDetection() { return true; }
unsigned chipId() { return 0; }
#endif

bool noticePending = false;

}  // namespace

void checkAtBoot() {
  if (!kApplies) return;
  if (firstDetection()) {
    LOG_INF("TOUCH", "Touch controller answered (chip ID 0x%02X)", chipId());
    return;
  }
  LOG_ERR("TOUCH", "Touch controller did not answer on the I2C bus; detecting it again");
  delay(200);
  if (secondDetection()) {
    LOG_INF("TOUCH", "Touch controller answered the second detection (chip ID 0x%02X)", chipId());
    return;
  }
  LOG_ERR("TOUCH", "Touch screen not detected: buttons only until the next restart");
  noticePending = true;
}

void serviceLoop() {
  if (!noticePending || millis() < 3000 || activityManager.hasPendingChange()) return;
  noticePending = false;
  auto notice = std::make_unique<ConfirmationActivity>(renderer, mappedInputManager, tr(STR_TOUCH_NOT_DETECTED),
                                                       tr(STR_TOUCH_NOT_DETECTED_HINT));
  notice->setOptionLabels(StrId::STR_CANCEL, StrId::STR_OK);
  notice->showConfirmOnly();
  activityManager.pushActivity(std::move(notice));
  LOG_INF("TOUCH", "Touch screen notice shown");
}

}  // namespace TouchPresence
