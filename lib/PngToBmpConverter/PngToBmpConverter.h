#pragma once

#include <HalStorage.h>

#include "../GfxRenderer/ImageToneProfile.h"

class Print;

class PngToBmpConverter {
  static bool pngFileToBmpStreamInternal(FsFile& pngFile, Print& bmpOut, int targetWidth, int targetHeight, bool cover,
                                         bool crop = true, bool adaptiveContain = false,
                                         ImageToneProfile toneProfile = ImageToneProfile::Legacy);

 public:
  // True when the last conversion failed because of the image itself (not a PNG, damaged,
  // too large, unsupported), so trying it again cannot succeed. False after a success or a lack
  // of memory.
  static bool lastFailureWasBadImage();
  static bool pngFileToBmpStream(FsFile& pngFile, Print& bmpOut, bool crop = true,
                                 ImageToneProfile toneProfile = ImageToneProfile::Legacy);
  // A cover thumbnail (kCoverBits per pixel).
  static bool pngFileToCoverBmp(FsFile& pngFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight,
                                bool adaptiveContain = false);
};
