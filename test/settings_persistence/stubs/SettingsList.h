#pragma once
// A short settings list for the settings persistence test: the real one (src/SettingsList.h)
// pulls in the whole settings UI. These few entries go through the generic JSON read and write
// of CrossPointSettings like any other; the rest of the file is written field by field there.
#include <I18n.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "CrossPointSettings.h"

enum class SettingType { TOGGLE, ENUM, ACTION, VALUE, STRING, SECTION_HEADER, SUBMENU };

struct SettingInfo {
  struct ValueRange {
    uint16_t min;
    uint16_t max;
    uint16_t step;
  };
  SettingType type = SettingType::TOGGLE;
  uint8_t CrossPointSettings::* valuePtr = nullptr;
  uint16_t CrossPointSettings::* value16Ptr = nullptr;
  std::vector<StrId> enumValues;
  std::vector<uint8_t> enumRawValues;
  std::vector<std::string> enumStringValues;
  ValueRange valueRange = {};
  const char* key = nullptr;
  bool obfuscated = false;
  size_t stringOffset = 0;
  size_t stringMaxLen = 0;
};

inline size_t settingEnumOptionCount(const SettingInfo& setting) {
  return setting.enumStringValues.empty() ? setting.enumValues.size() : setting.enumStringValues.size();
}

using SettingVisitor = void (*)(SettingInfo&&, void*);
void forEachBaseSetting(SettingVisitor visitor, void* context);

template <typename Visitor>
void forEachBaseSetting(Visitor&& visitor) {
  forEachBaseSetting(
      [](SettingInfo&& setting, void* context) {
        (*static_cast<std::remove_reference_t<Visitor>*>(context))(std::move(setting));
      },
      &visitor);
}
