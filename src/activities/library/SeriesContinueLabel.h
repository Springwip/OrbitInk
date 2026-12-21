#pragma once

#include <I18nKeys.h>

namespace library {

// The "Continue the series" button names the next volume to read. A volume with a reading
// position is resumed; one never opened, or reset to its start, is started.
inline StrId seriesContinueLabel(const bool hasVolumeNumber, const bool started) {
  if (hasVolumeNumber) {
    return started ? StrId::STR_LIBRARY_RESUME_VOLUME_FORMAT : StrId::STR_LIBRARY_START_VOLUME_FORMAT;
  }
  return started ? StrId::STR_HOME_RESUME : StrId::STR_SHEET_START;
}

}  // namespace library
