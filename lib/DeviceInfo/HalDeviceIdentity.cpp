#include <BoardConfig.h>

#include "HalDeviceInfo.h"

#if FREEINK_DEVICE_EEGO_A4 && !defined(SIMULATOR)
#include <EegoDeviceId.h>
#include <Logging.h>

#include <cstdio>
#endif

namespace HalDeviceInfo {
bool readEegoUid(char (&uid)[9]) {
  uid[0] = '\0';
#if FREEINK_DEVICE_EEGO_A4 && !defined(SIMULATOR)
  uint32_t value = 0;
  if (!freeink::readEegoA4Uid(value)) {
    LOG_ERR("ABOUT", "Failed to read EEGO factory UID");
    return false;
  }
  // The factory UID is the 24-bit MAC suffix: at most eight decimal digits.
  if (value > 0xFFFFFFu) {
    LOG_ERR("ABOUT", "EEGO factory UID out of range: %lu", static_cast<unsigned long>(value));
    return false;
  }
  const int written = snprintf(uid, sizeof(uid), "%lu", static_cast<unsigned long>(value));
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(uid)) {
    uid[0] = '\0';
    LOG_ERR("ABOUT", "Failed to format EEGO factory UID");
    return false;
  }
  return true;
#else
  return false;
#endif
}

}  // namespace HalDeviceInfo
