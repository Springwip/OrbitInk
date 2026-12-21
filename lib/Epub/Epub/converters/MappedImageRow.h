#pragma once

#include <GfxRenderer.h>

#include <cstdint>

#include "DirectPixelWriter.h"
#include "ImageToFramebufferDecoder.h"
#include "PixelCache.h"

namespace ImageToneMapping {

// Both the live framebuffer and the PXC stream receive the exact same levels.
// The mapper owns its row buffers; this never allocates or re-dithers output.
// A failed cache write clears `caching` (the decoder then drops the partial file).
inline void writeRow(GfxRenderer& renderer, const RenderConfig& config, const int screenWidth, const int screenHeight,
                     PixelCache& cache, bool& caching, const int dstY, const uint8_t* levels, const int width) {
  const int outY = config.y + dstY;
  DirectPixelWriter pw;
  pw.init(renderer, config.useGrayscale, config.finalMonochrome);
  pw.beginRow(outY);
  DirectCacheWriter cw;
  if (caching) {
    if (!cache.advanceTo(dstY)) {
      caching = false;
    } else {
      cw.init(cache.buffer, cache.bytesPerRow, cache.bandRows, cache.originX);
      cw.beginRow(outY, config.y + cache.bandStart);
    }
  }
  const bool rowOnScreen = outY >= 0 && outY < screenHeight;
  for (int x = 0; x < width; ++x) {
    const int outX = config.x + x;
    const uint8_t value = config.finalMonochrome ? levels[x] * 3 : levels[x];
    if (rowOnScreen && outX >= 0 && outX < screenWidth) {
      pw.writePixel(outX, value);
    }
    // Cache all image pixels even when the live framebuffer clips the row.
    if (caching) cw.writePixel(outX, value);
  }
}

}  // namespace ImageToneMapping
