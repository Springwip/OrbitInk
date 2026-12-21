#pragma once

#include <stdint.h>

#include <string>

#include "ImageToFramebufferDecoder.h"

class JpegToFramebufferConverter final : public ImageToFramebufferDecoder {
 public:
  static bool getDimensionsStatic(const std::string& imagePath, ImageDimensions& out);

  bool decodeToFramebuffer(const std::string& imagePath, GfxRenderer& renderer, const RenderConfig& config) override;

  bool getDimensions(const std::string& imagePath, ImageDimensions& dims) const override {
    return getDimensionsStatic(imagePath, dims);
  }

  static bool supportsFormat(const std::string& extension);
  const char* getFormatName() const override { return "JPEG"; }

  // How the last decodeToFramebuffer() call drew its image, for logs and tests.
  struct DecodeReport {
    uint8_t scaleDenom = 0;       // 1, 2, 4 or 8: the decoded picture against the source
    bool progressiveSdk = false;  // the SDK's progressive decoder, not JPEGDEC
    bool mapped = false;          // area average + tone mapper, not ordered dithering
    uint32_t decodeMs = 0;
  };
  static const DecodeReport& lastDecodeReport() { return lastReport; }

 private:
  enum class MappedResult : uint8_t { Done, Fallback };
  // Progressive JPEG at the scale its output needs (SDK decoder, coefficient
  // store in PSRAM), area-averaged and quantised by the tone mapper. Fallback:
  // not progressive, no PSRAM or memory, or a decode failure; JPEGDEC's 1/8
  // decode then draws the image.
  MappedResult decodeProgressiveMapped(const std::string& imagePath, GfxRenderer& renderer, const RenderConfig& config);
  static DecodeReport lastReport;
};
