#pragma once

#include <cstdint>

enum class ImageToneProfile : uint8_t { Legacy, Even, PiccoCover };

constexpr ImageToneProfile imageToneProfile(bool evenLevels) {
  return evenLevels ? ImageToneProfile::Even : ImageToneProfile::Legacy;
}

constexpr const char* coverToneSuffix(ImageToneProfile profile) {
  switch (profile) {
    case ImageToneProfile::Legacy:
      return "";
    case ImageToneProfile::Even:
      return "_absolute";
    case ImageToneProfile::PiccoCover:
      return "_picco_image";
  }
  return "";
}

// "" while the panel's image gray levels are evenly spaced, else "_lv" + the four levels in
// hex (set with them by setPanelGrayLevels(), BitmapHelpers.h): part of cached Even image
// names, so images converted for other levels are converted again.
inline char g_panelGrayLevelsTag[12] = "";

// The cache-name tag for images converted under `profile` (only Even follows the panel).
inline const char* panelGrayLevelsTag(const ImageToneProfile profile) {
  return profile == ImageToneProfile::Even ? g_panelGrayLevelsTag : "";
}
