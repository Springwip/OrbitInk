#pragma once

#include <HalStorage.h>

#include "../GfxRenderer/ImageToneProfile.h"

class Print;
struct JpegThumbnailTarget {
  Print& output;
  int width;
  int height;
};

class JpegToBmpConverter {
  static bool jpegFileToBmpStreamInternal(FsFile& jpegFile, Print& bmpOut, int targetWidth, int targetHeight,
                                          bool cover, bool crop = true, bool adaptiveContain = false,
                                          ImageToneProfile toneProfile = ImageToneProfile::Legacy,
                                          const JpegThumbnailTarget* second = nullptr);

 public:
  // True when the last conversion failed because of the image itself (not a JPEG, damaged,
  // too large), so trying it again cannot succeed. False after a success, a lack of memory or a
  // failed write to the output.
  static bool lastFailureWasBadImage();
  static bool jpegFileToThumbnailPair(FsFile& jpegFile, const JpegThumbnailTarget& first,
                                      const JpegThumbnailTarget& second);
  static bool jpegFileToBmpStream(FsFile& jpegFile, Print& bmpOut, bool crop = true,
                                  ImageToneProfile toneProfile = ImageToneProfile::Legacy);
  // A sleep image in 2 bits, cropped to or fitted in width x height. Unlike a book cover, it may be
  // as large as a phone's photo (MAX_PICTURE_SIDE): it is then decoded at a reduced scale, and a
  // small one is enlarged smoothly.
  static constexpr int MAX_PICTURE_SIDE = 6144;
  static bool jpegFileToPictureBmp(FsFile& jpegFile, Print& bmpOut, int width, int height, bool crop,
                                   ImageToneProfile toneProfile);
  // Convert with custom target size (for thumbnails)
  // A cover thumbnail: 1-bit BMP (black and white dots), 16 greys on the panels that show them
  // (kCoverBits).
  static bool jpegFileToCoverBmp(FsFile& jpegFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight,
                                 bool adaptiveContain = false);
};
