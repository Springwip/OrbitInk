#pragma once

#include <ImageToneProfile.h>

#include <string>

class GfxRenderer;

// Sleep images as the screen takes them: a BMP of its size and grey levels, converted once from a
// BMP, PNG or JPEG file and kept on the card.
namespace PreparedSleepImage {

bool isSupported(const std::string& path);

// Whether pinning `path` must change the sleep screen to Custom for the image to be shown.
bool pinNeedsCustomScreen(const std::string& path);

// The prepared copy of `path` for a width x height area, converted now unless the card already has
// it. Empty when the image cannot be read or converted.
std::string prepare(const GfxRenderer& renderer, const std::string& path, int width, int height, bool crop,
                    ImageToneProfile toneProfile);

}  // namespace PreparedSleepImage
