#pragma once

#include <HalStorage.h>

#include "../GfxRenderer/ImageToneProfile.h"

class Print;

// Transparent parts come out white, like the page.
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
  // A sleep image in 2 bits, cropped to or fitted in width x height. Unlike a book cover, it may
  // measure up to MAX_PICTURE_SIDE, and a small one is enlarged smoothly.
  static constexpr int MAX_PICTURE_SIDE = 4096;
  static bool pngFileToPictureBmp(FsFile& pngFile, Print& bmpOut, int width, int height, bool crop,
                                  ImageToneProfile toneProfile);
  // A cover thumbnail (kCoverBits per pixel).
  static bool pngFileToCoverBmp(FsFile& pngFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight,
                                bool adaptiveContain = false);
};
