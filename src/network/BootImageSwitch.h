#pragma once

// The order of FirmwareFlasher's switchBootImage, apart from the hardware so a native test
// drives it (test/boot_image_switch, beta.3 REV-w). Every installed image (OTA, SD update,
// rescue, other-slot rollback) becomes the boot image through these steps: an image older
// than the single data folder gets the old data layout first, and if the switch then
// fails, this firmware keeps running and its layout comes back.

namespace firmware_flash {

enum class BootSwitchOutcome { Switched, DataLayoutFailed, SwitchFailed };

struct BootSwitchSteps {
  bool (*prepareForImage)(bool imageKnowsDataFolder);
  bool (*switchTo)(const void* bootImage);
  void (*restoreAfterCancelledInstall)();
};

inline BootSwitchOutcome runBootSwitch(const void* bootImage, const bool imageKnowsDataFolder,
                                       const BootSwitchSteps& steps) {
  if (!steps.prepareForImage(imageKnowsDataFolder)) return BootSwitchOutcome::DataLayoutFailed;
  if (!steps.switchTo(bootImage)) {
    if (!imageKnowsDataFolder) steps.restoreAfterCancelledInstall();
    return BootSwitchOutcome::SwitchFailed;
  }
  return BootSwitchOutcome::Switched;
}

}  // namespace firmware_flash
