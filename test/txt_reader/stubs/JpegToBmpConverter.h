#pragma once

#include <HalStorage.h>
#include <ImageToneProfile.h>

// The TXT cover path is not under test here.
class JpegToBmpConverter {
 public:
  static bool jpegFileToBmpStream(FsFile&, Print&, bool = true, ImageToneProfile = ImageToneProfile::Legacy) {
    return false;
  }
};
