#pragma once

#include <HalStorage.h>

#include "../GfxRenderer/ImageToneProfile.h"

class Print;

class GifToBmpConverter {
  static bool gifFileToBmpStreamInternal(FsFile& gifFile, Print& bmpOut, int targetWidth, int targetHeight, bool oneBit,
                                         bool crop = true, ImageToneProfile toneProfile = ImageToneProfile::Legacy,
                                         bool adaptiveContain = false);

 public:
  static bool gifFileToBmpStream(FsFile& gifFile, Print& bmpOut, bool crop = true,
                                 ImageToneProfile toneProfile = ImageToneProfile::Legacy);
  static bool gifFileTo1BitBmpStreamWithSize(FsFile& gifFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight,
                                             bool adaptiveContain = false);
  // True when the last conversion failed because of the image itself (not a GIF, damaged,
  // interlaced, too large), so trying it again cannot succeed. False after a success, a lack of
  // memory or a failed write to the output.
  static bool lastFailureWasBadImage();
};
