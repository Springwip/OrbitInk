#pragma once

#include <ImageToneMapper.h>

#include <cstdint>

#include "DitherUtils.h"

// Book images (PNG and JPEG) on their way to the panel: rows of 8-bit luminance
// go through the SDK tone mapper (area average, then error diffusion), which only
// holds a few rows of the output width. One quantisation for every format: the
// panel's own gray levels, Sierra Lite with serpentine rows, and the paper snap
// the ordered-dither path already applied (beta.6 images, step 1).
namespace ImageToneMapping {

// Grayscale replays and the standalone viewer must never independently choose
// a different quantizer as heap admission changes. Only cached BW decodes may
// use optional mapping; their exact levels are replayed from that cache.
inline bool mayMap(bool dithering, bool bwPass, bool caching) { return dithering && bwPass && caching; }

inline uint8_t blendWhite(uint8_t gray, uint8_t alpha) {
  return static_cast<uint8_t>((gray * alpha + 255 * (255 - alpha)) / 255);
}

// Admission for the SDK's width-sized scratch and uint16_t bin counts. This
// optional quality path must never crowd out the decoder or cache stream. The
// image is reduced or kept at its size (an enlargement keeps the interpolating
// paths): at the same size the mapper still replaces ordered dithering.
inline bool admits(int srcWidth, int srcHeight, int dstWidth, int dstHeight, uint32_t freeHeap, uint32_t maxAlloc) {
  if (srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0 || dstWidth > 65535 || dstWidth > srcWidth ||
      dstHeight > srcHeight) {
    return false;
  }
  // The largest integer-binned footprint is ceil(src/dst) on each axis.
  // More than 65535 samples would wrap SDK accCnt_ (and invalidate the mean).
  const uint64_t cols = (static_cast<uint64_t>(srcWidth) + dstWidth - 1) / dstWidth;
  const uint64_t rows = (static_cast<uint64_t>(srcHeight) + dstHeight - 1) / dstHeight;
  if (cols * rows > 65535) return false;
  constexpr uint64_t HEADROOM = 16U * 1024U;
  constexpr uint64_t ALLOCATOR_MARGIN = 512;
  const uint64_t total = 2ULL * srcWidth + 17ULL * dstWidth + 16;
  const uint64_t columns = 2ULL * srcWidth;
  const uint64_t errors = 4ULL * (dstWidth + 2);
  const uint64_t largest = columns > errors ? columns : errors;
  return total + HEADROOM + ALLOCATOR_MARGIN <= freeHeap && largest + ALLOCATOR_MARGIN <= maxAlloc;
}

// Output levels: black and white for monochrome pages (stored as 0 and 3), else
// the four the gray passes draw.
inline int levelCount(const bool finalMonochrome) { return finalMonochrome ? 2 : 4; }

// How this panel shows them: the decoder's panelLevels (RenderConfig) (the EEGO A4's measured
// 0/87/168/255) or evenly spaced levels. Grays within PAPER_SNAP of black or
// white print solid, as the ordered-dither path did: paper stays clean.
inline freeink::ImageToneMapper::Options options(const bool finalMonochrome, const uint8_t (*panelLevels)[4]) {
  freeink::ImageToneMapper::Options options;
  options.levels = !finalMonochrome && panelLevels ? *panelLevels : nullptr;
  options.diffusion = freeink::ImageToneMapper::Diffusion::SierraLite;
  options.serpentine = true;
  options.paperSnap = PAPER_SNAP;
  return options;
}

inline bool begin(freeink::ImageToneMapper& mapper, int srcWidth, int srcHeight, int dstWidth, int dstHeight,
                  const bool finalMonochrome, const uint8_t (*panelLevels)[4], freeink::ImageToneMapper::RowSink sink,
                  void* sinkCtx) {
  return mapper.begin(srcWidth, srcHeight, dstWidth, dstHeight, levelCount(finalMonochrome), sink, sinkCtx,
                      options(finalMonochrome, panelLevels));
}

}  // namespace ImageToneMapping
