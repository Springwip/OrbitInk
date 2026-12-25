#pragma once

#include <HalScalableFont.h>
#include <SdCardFontRegistry.h>
#include <StoragePaths.h>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "AppCapabilities.h"

class GfxRenderer;

// The persisted filename-font choice fills missing characters in shared UI fonts.
class FilenameFontSystem {
 public:
  struct Family {
    std::string name;
    FontLoadError error = FontLoadError::None;
  };
  bool discover(std::vector<Family>& families);
  FontLoadError lastError() const { return lastError_; }
  static constexpr const char* FONT_DIR = ORBITINK_EXTRA_DIR "/languages/fonts";
  bool ensureLoaded(GfxRenderer& renderer);
  void release(GfxRenderer& renderer);
  // File-transfer screens can replace fonts or hand the SD card to the host.
  // Keep the suspension across child screens until storage is safe again.
  void suspend(GfxRenderer& renderer);
  void resume();
  void invalidate() { dirty_.store(true, std::memory_order_release); }
  void invalidateForPath(const char* path);
  uint32_t fingerprint() const;
#if ORBITINK_UI_DENSITY_HIGH
  // Gives an interface face registered at an exact pixel size (uiFont()) the same characters.
  void extendInterfaceFont(GfxRenderer& renderer, int fontId, int pixels);
#endif

 private:
  std::atomic<bool> dirty_{true};
  unsigned suspensionCount_ = 0;
  char attemptedFamily_[64] = {};
  std::unique_ptr<HalScalableFont> regular_, bold_;
  std::string regularPath_, boldPath_;
  FontLoadError lastError_ = FontLoadError::None;
  FontLoadError scanFamily(const char* name, SdCardFontFamilyInfo& family);
};

extern FilenameFontSystem filenameFontSystem;
