#pragma once
struct CrossPointSettingsStub {
  const char* getEffectiveDeviceName() const { return "test-reader"; }
};
inline CrossPointSettingsStub SETTINGS;
