#include "JpegToFramebufferConverter.h"

#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <ImageToneMapper.h>
#include <JPEGDEC.h>
#include <Logging.h>
#include <Memory.h>
#include <MemoryBudget.h>
#include <ProgressiveJpeg.h>

#include <cstddef>
#include <cstring>

#include "DirectPixelWriter.h"
#include "DitherUtils.h"
#include "ImageToneMapping.h"
#include "MappedImageRow.h"
#include "PixelCache.h"

namespace {

// Context struct passed through JPEGDEC callbacks to avoid global mutable state.
// The draw callback receives this via pDraw->pUser (set by setUserPointer()).
// The file I/O callbacks receive the FsFile* via pFile->fHandle (set by jpegOpen()).
struct JpegContext {
  GfxRenderer* renderer{nullptr};
  const RenderConfig* config{nullptr};
  int screenWidth{0};
  int screenHeight{0};

  // Source dimensions after JPEGDEC's built-in scaling
  int scaledSrcWidth{0};
  int scaledSrcHeight{0};

  // Final output dimensions
  int dstWidth{0};
  int dstHeight{0};

  // Fine scale in 16.16 fixed-point (ESP32-C3 has no FPU).
  // X and Y axes use separate scale factors: the aspect ratio of the output (dstWidth/dstHeight)
  // may differ from the source (srcWidth/srcHeight) due to integer rounding of displayHeight.
  // Using a single (X-based) scale for both axes causes the wrong srcRow to be skipped
  // during nearest-neighbor downscaling, potentially losing critical image content.
  int32_t fineScaleFPX{1 << 16};  // X: src -> dst column mapping
  int32_t invScaleFPX{1 << 16};   // X: dst -> src column mapping
  int32_t fineScaleFPY{1 << 16};  // Y: src -> dst row mapping
  int32_t invScaleFPY{1 << 16};   // Y: dst -> src row mapping

  PixelCache cache;
  bool caching{false};
  uint32_t lastYieldMs{0};

  // Mapped decode (cached BW pass): JPEGDEC's blocks gather into one MCU-row
  // band of the scaled source, whose rows then feed the tone mapper in order.
  freeink::ImageToneMapper* toneMapper{nullptr};
  uint8_t* band{nullptr};
  int bandRows{0};
  int nextSourceY{0};
};

// File I/O callbacks use pFile->fHandle to access the FsFile*,
// avoiding the need for global file state.
void* jpegOpen(const char* filename, int32_t* size) {
  auto f = makeUniqueNoThrow<FsFile>();
  if (!f) {
    LOG_ERR("JPG", "OOM: JPEG file handle (%u free, %u max alloc)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return nullptr;
  }
  if (!Storage.openFileForRead("JPG", std::string(filename), *f)) {
    return nullptr;
  }
  *size = f->size();
  return f.release();  // JPEGDEC owns this handle until jpegClose deletes it.
}

void jpegClose(void* handle) {
  FsFile* f = reinterpret_cast<FsFile*>(handle);
  if (f) {
    f->close();
    delete f;
  }
}

// JPEGDEC tracks file position via pFile->iPos internally (e.g. JPEGGetMoreData
// checks iPos < iSize to decide whether more data is available). The callbacks
// MUST maintain iPos to match the actual file position, otherwise progressive
// JPEGs with large headers fail during parsing.
// JPEGDEC takes missing bytes for the end of the file and still reports a decoded picture.
// Pictures are decoded one at a time; decodeToFramebuffer() clears this before each.
bool jpegCardReadFailed = false;

int32_t jpegRead(JPEGFILE* pFile, uint8_t* pBuf, int32_t len) {
  FsFile* f = reinterpret_cast<FsFile*>(pFile->fHandle);
  if (!f) return 0;
  int32_t bytesRead = f->read(pBuf, len);
  if (bytesRead < 0 || (bytesRead == 0 && len > 0 && pFile->iPos < pFile->iSize)) {
    jpegCardReadFailed = true;
    return 0;
  }
  pFile->iPos += bytesRead;
  return bytesRead;
}

int32_t jpegSeek(JPEGFILE* pFile, int32_t pos) {
  FsFile* f = reinterpret_cast<FsFile*>(pFile->fHandle);
  if (!f) return -1;
  if (!f->seek(pos)) return -1;
  pFile->iPos = pos;
  return pos;
}

// The parser uses this conservative admission budget before extracting an
// image. Keep it in sync with the actual pinned JPEGDEC object below.
static_assert(sizeof(JPEGDEC) <= MemoryBudget::JPEG_DECODER_APPROX_BYTES, "JPEGDEC exceeded its shared memory budget");
static_assert(alignof(JPEGDEC) <= alignof(std::max_align_t), "JPEGDEC needs unsupported heap alignment");

bool initJpegDecoder(HeapObject<JPEGDEC>& decoder, const char* imagePath) {
  const MemoryPool preferredPool = MemoryBudget::jpegDecoderPool(sizeof(JPEGDEC));
  if (preferredPool == MemoryPool::None) {
    MemoryBudget::hasHeapForJpegDecoder("JPG", sizeof(JPEGDEC), imagePath);
    return false;
  }

  if (decoder.init(preferredPool)) {
    const auto internal = byteHeapSnapshot(MemoryPool::Internal);
    const auto psram = byteHeapSnapshot(MemoryPool::Psram);
    LOG_DBG("JPG", "JPEG decoder pool=%s bytes=%u; internal free=%u max=%u; psram free=%u max=%u",
            memoryPoolName(decoder.pool()), static_cast<unsigned>(sizeof(JPEGDEC)),
            static_cast<unsigned>(internal.free), static_cast<unsigned>(internal.largest),
            static_cast<unsigned>(psram.free), static_cast<unsigned>(psram.largest));
    return true;
  }

  if (preferredPool != MemoryPool::Psram) {
    const auto internal = byteHeapSnapshot(MemoryPool::Internal);
    const auto psram = byteHeapSnapshot(MemoryPool::Psram);
    LOG_ERR("JPG",
            "Failed to allocate JPEG decoder in internal heap (%u bytes; internal free=%u max=%u; psram free=%u "
            "max=%u)",
            static_cast<unsigned>(sizeof(JPEGDEC)), static_cast<unsigned>(internal.free),
            static_cast<unsigned>(internal.largest), static_cast<unsigned>(psram.free),
            static_cast<unsigned>(psram.largest));
    return false;
  }

  // A pool snapshot is only a preflight. If PSRAM changed before allocation,
  // take a fresh snapshot and use the established internal route only when it
  // remains safe; never weaken the C3 threshold as a fallback.
  const auto internal = byteHeapSnapshot(MemoryPool::Internal);
  const auto psram = byteHeapSnapshot(MemoryPool::Psram);
  LOG_ERR("JPG",
          "Failed to allocate JPEG decoder in PSRAM (%u bytes; internal free=%u max=%u; psram free=%u max=%u); "
          "checking internal fallback",
          static_cast<unsigned>(sizeof(JPEGDEC)), static_cast<unsigned>(internal.free),
          static_cast<unsigned>(internal.largest), static_cast<unsigned>(psram.free),
          static_cast<unsigned>(psram.largest));
  if (!MemoryBudget::canUseInternalHeapForJpegDecoder(internal)) {
    MemoryBudget::hasHeapForJpegDecoder("JPG", sizeof(JPEGDEC), imagePath);
    return false;
  }
  if (!decoder.init(MemoryPool::Internal)) {
    LOG_ERR("JPG", "Failed to allocate JPEG decoder in safe internal fallback (%u bytes)",
            static_cast<unsigned>(sizeof(JPEGDEC)));
    return false;
  }

  LOG_DBG("JPG", "JPEG decoder pool=internal fallback bytes=%u; internal free=%u max=%u; psram free=%u max=%u",
          static_cast<unsigned>(sizeof(JPEGDEC)), static_cast<unsigned>(byteHeapSnapshot(MemoryPool::Internal).free),
          static_cast<unsigned>(byteHeapSnapshot(MemoryPool::Internal).largest),
          static_cast<unsigned>(byteHeapSnapshot(MemoryPool::Psram).free),
          static_cast<unsigned>(byteHeapSnapshot(MemoryPool::Psram).largest));
  return true;
}

// Choose JPEGDEC's built-in scale factor for coarse downscaling.
// Returns the scale denominator (1, 2, 4, or 8) and sets jpegScaleOption.
int chooseJpegScale(float targetScale, int& jpegScaleOption) {
  if (targetScale <= 0.125f) {
    jpegScaleOption = JPEG_SCALE_EIGHTH;
    return 8;
  }
  if (targetScale <= 0.25f) {
    jpegScaleOption = JPEG_SCALE_QUARTER;
    return 4;
  }
  if (targetScale <= 0.5f) {
    jpegScaleOption = JPEG_SCALE_HALF;
    return 2;
  }
  jpegScaleOption = 0;
  return 1;
}

// Scale for the mapped decode: the smallest picture that still has two source
// pixels per output pixel on both axes, so the area average has something to
// average (a 1/2 decode is a quarter of the pixels of the full one). Returns
// 1, 2, 4 or 8.
int mappedDecodeScale(const int srcWidth, const int srcHeight, const int dstWidth, const int dstHeight) {
  for (const int denom : {8, 4, 2}) {
    if (static_cast<int64_t>(srcWidth) >= int64_t{2} * dstWidth * denom &&
        static_cast<int64_t>(srcHeight) >= int64_t{2} * dstHeight * denom) {
      return denom;
    }
  }
  return 1;
}

int jpegScaleOptionFor(const int denom) {
  switch (denom) {
    case 8:
      return JPEG_SCALE_EIGHTH;
    case 4:
      return JPEG_SCALE_QUARTER;
    case 2:
      return JPEG_SCALE_HALF;
    default:
      return 0;
  }
}

// The output size: the exact one the layout measured, or the source fitted in
// maxWidth x maxHeight without enlarging it.
// targetScale is the overall reduction chooseJpegScale() works from.
bool destinationSize(const int srcWidth, const int srcHeight, const RenderConfig& config, int& destWidth,
                     int& destHeight, float& targetScale) {
  if (config.useExactDimensions && config.maxWidth > 0 && config.maxHeight > 0) {
    destWidth = config.maxWidth;
    destHeight = config.maxHeight;
    targetScale = (float)destWidth / srcWidth;
  } else {
    float scaleX = (config.maxWidth > 0 && srcWidth > config.maxWidth) ? (float)config.maxWidth / srcWidth : 1.0f;
    float scaleY = (config.maxHeight > 0 && srcHeight > config.maxHeight) ? (float)config.maxHeight / srcHeight : 1.0f;
    targetScale = (scaleX < scaleY) ? scaleX : scaleY;
    if (targetScale > 1.0f) targetScale = 1.0f;
    destWidth = (int)(srcWidth * targetScale);
    destHeight = (int)(srcHeight * targetScale);
  }
  return destWidth > 0 && destHeight > 0;
}

// A mapped decode's working memory beside the decoder: the MCU-row band (PSRAM
// when the board has it) and the tone mapper, whose rows are O(output width).
struct MappedScratch {
  HeapByteBuffer band;
  std::unique_ptr<freeink::ImageToneMapper> mapper;
};

bool allocateMappedScratch(MappedScratch& scratch, const size_t bandBytes) {
  if (psramHeapAvailable() && MemoryBudget::canAllocatePsram(bandBytes)) {
    scratch.band = makePsramByteBufferNoThrow(bandBytes);
  }
  if (!scratch.band && MemoryBudget::canAllocateInternal(bandBytes, MemoryBudget::IMAGE_DECODER_HEADROOM)) {
    scratch.band = makeInternalByteBufferNoThrow(bandBytes);
  }
  scratch.mapper = makeUniqueNoThrow<freeink::ImageToneMapper>();
  if (!scratch.band || !scratch.mapper) {
    LOG_ERR("JPG", "No memory for a mapped decode (band %u bytes); using ordered dithering",
            static_cast<unsigned>(bandBytes));
    scratch.band.reset();
    scratch.mapper.reset();
    return false;
  }
  return true;
}

void mappedJpegRow(void* user, int dstY, const uint8_t* levels, int width) {
  auto* ctx = static_cast<JpegContext*>(user);
  ImageToneMapping::writeRow(*ctx->renderer, *ctx->config, ctx->screenWidth, ctx->screenHeight, ctx->cache,
                             ctx->caching, dstY, levels, width);
}

// Copies one decoded block into the MCU-row band; once the row's last block is
// in, its source rows go to the tone mapper. Rows must arrive top to bottom:
// error diffusion depends on every row above.
int feedMappedBlock(JpegContext* ctx, const JPEGDRAW* pDraw) {
  const uint8_t* pixels = reinterpret_cast<const uint8_t*>(pDraw->pPixels);
  const int stride = pDraw->iWidth;
  const int blockX = pDraw->x;
  const int blockY = pDraw->y;
  const int used = pDraw->iWidthUsed;
  int rows = pDraw->iHeight;
  if (stride <= 0 || rows <= 0 || used <= 0 || blockX < 0) return 1;
  if (blockY != ctx->nextSourceY || rows > ctx->bandRows) {
    LOG_ERR("JPG", "Unexpected block order for the tone mapper (y=%d, expected %d, %d rows)", blockY, ctx->nextSourceY,
            rows);
    return 0;
  }
  if (blockY + rows > ctx->scaledSrcHeight) rows = ctx->scaledSrcHeight - blockY;
  const int width = blockX + used <= ctx->scaledSrcWidth ? used : ctx->scaledSrcWidth - blockX;
  for (int r = 0; r < rows && width > 0; ++r) {
    memcpy(ctx->band + static_cast<size_t>(r) * ctx->scaledSrcWidth + blockX, pixels + static_cast<size_t>(r) * stride,
           width);
  }
  if (blockX + used < ctx->scaledSrcWidth) return 1;  // more blocks in this MCU row
  for (int r = 0; r < rows; ++r) {
    ctx->toneMapper->addSourceRow(ctx->band + static_cast<size_t>(r) * ctx->scaledSrcWidth);
  }
  ctx->nextSourceY += rows;
  return ctx->caching ? 1 : 0;  // a failed cache write ends the decode
}

// Progressive JPEG source for the SDK decoder: the book's file, or its bytes
// already in memory. Reads yield now and then (a full decode can take seconds).
struct ProgressiveSource {
  FsFile file;
  const uint8_t* data{nullptr};
  size_t size{0};
  size_t pos{0};
  uint32_t lastYieldMs{0};

  bool open(const std::string& imagePath, const RenderConfig& config) {
    lastYieldMs = millis();
    if (config.sourceData) {
      data = config.sourceData;
      size = config.sourceSize;
      return true;
    }
    return Storage.openFileForRead("JPG", imagePath, file);
  }
  bool rewind() {
    pos = 0;
    return data || file.seek(0);
  }
  ~ProgressiveSource() {
    if (file.isOpen()) file.close();
  }

  static int32_t read(void* ctx, uint8_t* dst, uint32_t n) {
    auto* src = static_cast<ProgressiveSource*>(ctx);
    ImageToFramebufferDecoder::yieldDuringDecode(src->lastYieldMs);
    if (src->data) {
      const size_t left = src->size - src->pos;
      const size_t count = n < left ? n : left;
      memcpy(dst, src->data + src->pos, count);
      src->pos += count;
      return static_cast<int32_t>(count);
    }
    const int got = src->file.read(dst, n);
    if (got < 0 || (got == 0 && n > 0 && src->file.available() > 0)) {
      jpegCardReadFailed = true;
      return -1;
    }
    return got;
  }
};

struct ProgressiveRows {
  JpegContext* ctx;
  freeink::ImageToneMapper* mapper;
  static bool row(void* user, uint16_t /*y*/, const uint8_t* row, uint16_t /*width*/) {
    auto* rows = static_cast<ProgressiveRows*>(user);
    rows->mapper->addSourceRow(row);
    return rows->ctx->caching;  // a failed cache write ends the decode
  }
};

// Fixed-point 16.16 arithmetic avoids software float emulation on ESP32-C3 (no FPU).
constexpr int FP_SHIFT = 16;
constexpr int32_t FP_ONE = 1 << FP_SHIFT;
constexpr int32_t FP_MASK = FP_ONE - 1;

int jpegDrawCallback(JPEGDRAW* pDraw) {
  JpegContext* ctx = reinterpret_cast<JpegContext*>(pDraw->pUser);
  if (!ctx || !ctx->config || !ctx->renderer) return 0;

  ImageToFramebufferDecoder::yieldDuringDecode(ctx->lastYieldMs);
  if (ctx->toneMapper) return feedMappedBlock(ctx, pDraw);

  // In EIGHT_BIT_GRAYSCALE mode, pPixels contains 8-bit grayscale values
  // Buffer is densely packed: stride = pDraw->iWidth, valid columns = pDraw->iWidthUsed
  uint8_t* pixels = reinterpret_cast<uint8_t*>(pDraw->pPixels);
  const int stride = pDraw->iWidth;
  const int validW = pDraw->iWidthUsed;
  const int blockH = pDraw->iHeight;

  if (stride <= 0 || blockH <= 0 || validW <= 0) return 1;

  const bool useDithering = ctx->config->useDithering;
  const bool finalMonochrome = ctx->config->finalMonochrome;
  const auto quantize = [useDithering, finalMonochrome, ctx](uint8_t gray, int outX, int outY) -> uint8_t {
    if (finalMonochrome) {
      return quantizeGrayToMono(gray, outX - ctx->config->x, outY - ctx->config->y, useDithering);
    }
    if (!useDithering) return gray / 85;
    return ctx->config->panelLevels ? applyBayerDitherToLevels(gray, outX, outY, *ctx->config->panelLevels)
                                    : applyBayerDither4Level(gray, outX, outY);
  };
  bool caching = ctx->caching;
  const int32_t fineScaleFPX = ctx->fineScaleFPX;
  const int32_t invScaleFPX = ctx->invScaleFPX;
  const int32_t fineScaleFPY = ctx->fineScaleFPY;
  const int32_t invScaleFPY = ctx->invScaleFPY;
  GfxRenderer& renderer = *ctx->renderer;
  const int cfgX = ctx->config->x;
  const int cfgY = ctx->config->y;
  const int blockX = pDraw->x;
  const int blockY = pDraw->y;

  // Determine destination pixel range covered by this source block
  const int srcYEnd = blockY + blockH;
  const int srcXEnd = blockX + validW;

  int dstYStart = (int)((int64_t)blockY * fineScaleFPY >> FP_SHIFT);
  int dstYEnd = (srcYEnd >= ctx->scaledSrcHeight) ? ctx->dstHeight : (int)((int64_t)srcYEnd * fineScaleFPY >> FP_SHIFT);
  int dstXStart = (int)((int64_t)blockX * fineScaleFPX >> FP_SHIFT);
  int dstXEnd = (srcXEnd >= ctx->scaledSrcWidth) ? ctx->dstWidth : (int)((int64_t)srcXEnd * fineScaleFPX >> FP_SHIFT);

  // Pre-clamp destination ranges to screen bounds (eliminates per-pixel screen checks)
  int clampYMax = ctx->dstHeight;
  if (ctx->screenHeight - cfgY < clampYMax) clampYMax = ctx->screenHeight - cfgY;
  if (dstYStart < -cfgY) dstYStart = -cfgY;
  if (dstYEnd > clampYMax) dstYEnd = clampYMax;

  int clampXMax = ctx->dstWidth;
  if (ctx->screenWidth - cfgX < clampXMax) clampXMax = ctx->screenWidth - cfgX;
  if (dstXStart < -cfgX) dstXStart = -cfgX;
  if (dstXEnd > clampXMax) dstXEnd = clampXMax;

  if (dstYStart >= dstYEnd || dstXStart >= dstXEnd) return 1;

  // Pre-compute orientation and render-mode state once per callback invocation
  DirectPixelWriter pw;
  pw.init(renderer, ctx->config->useGrayscale, ctx->config->finalMonochrome);

  // The cache streams to disk one MCU-row band at a time. Flushing rows below
  // this block (raster order guarantees they are final) repositions the band;
  // cacheOriginY then maps screen rows to the band-local buffer rows. If a flush
  // write fails, stop caching for the rest of this decode (and let finalize drop
  // the partial file) rather than writing past the band buffer.
  DirectCacheWriter cw;
  int cacheOriginY = 0;
  if (caching) {
    // Reject a partial cache if a decoder ever exceeds the planned block height.
    if (dstYEnd - dstYStart > ctx->cache.maxBlockRows || !ctx->cache.advanceTo(dstYStart)) {
      caching = false;
      ctx->caching = false;
    } else {
      cw.init(ctx->cache.buffer, ctx->cache.bytesPerRow, ctx->cache.bandRows, ctx->cache.originX);
      cacheOriginY = ctx->config->y + ctx->cache.bandStart;
    }
  }

  // === 1:1 fast path: no scaling math ===
  if (fineScaleFPX == FP_ONE && fineScaleFPY == FP_ONE) {
    for (int dstY = dstYStart; dstY < dstYEnd; dstY++) {
      const int outY = cfgY + dstY;
      pw.beginRow(outY);
      if (caching) cw.beginRow(outY, cacheOriginY);
      const uint8_t* row = &pixels[(dstY - blockY) * stride];
      for (int dstX = dstXStart; dstX < dstXEnd; dstX++) {
        const int outX = cfgX + dstX;
        uint8_t gray = row[dstX - blockX];
        const uint8_t dithered = quantize(gray, outX, outY);
        pw.writePixel(outX, dithered);
        if (caching) cw.writePixel(outX, dithered);
      }
    }
    return 1;
  }

  // === Bilinear interpolation (upscale: fineScale > 1.0) ===
  // Smooths block boundaries that would otherwise create visible banding
  // on progressive JPEG DC-only decode (1/8 resolution upscaled to target).
  if (fineScaleFPX > FP_ONE || fineScaleFPY > FP_ONE) {
    // Safe X range where lx0 and lx0+1 are both in [0, validW-1]; only the few edge pixels
    // outside it need clamping. The rounded forward and inverse scales are not exact
    // reciprocals: use the sampler's own inverse scale, or the interior loop reads outside
    // this block (CrossPoint d1039deb, #4822).
    const auto sourceX = [&](const int x) { return (int64_t{x} * invScaleFPX) >> FP_SHIFT; };
    int safeXStart = dstXStart;
    int safeXEnd = dstXEnd;
    while (safeXStart < safeXEnd && sourceX(safeXStart) < blockX) ++safeXStart;
    while (safeXEnd > safeXStart && sourceX(safeXEnd - 1) >= srcXEnd - 1) --safeXEnd;

    for (int dstY = dstYStart; dstY < dstYEnd; dstY++) {
      const int outY = cfgY + dstY;
      pw.beginRow(outY);
      if (caching) cw.beginRow(outY, cacheOriginY);
      const int32_t srcFyFP = dstY * invScaleFPY;
      const int32_t fy = srcFyFP & FP_MASK;
      const int32_t fyInv = FP_ONE - fy;
      int ly0 = (srcFyFP >> FP_SHIFT) - blockY;
      int ly1 = ly0 + 1;
      if (ly0 < 0) ly0 = 0;
      if (ly1 < 0) ly1 = 0;
      if (ly0 >= blockH) ly0 = blockH - 1;
      if (ly1 >= blockH) ly1 = blockH - 1;

      const uint8_t* row0 = &pixels[ly0 * stride];
      const uint8_t* row1 = &pixels[ly1 * stride];

      // Left edge (with X boundary clamping)
      for (int dstX = dstXStart; dstX < safeXStart; dstX++) {
        const int outX = cfgX + dstX;
        const int32_t srcFxFP = dstX * invScaleFPX;
        const int32_t fx = srcFxFP & FP_MASK;
        const int32_t fxInv = FP_ONE - fx;
        int lx0 = (srcFxFP >> FP_SHIFT) - blockX;
        int lx1 = lx0 + 1;
        if (lx0 < 0) lx0 = 0;
        if (lx1 < 0) lx1 = 0;
        if (lx0 >= validW) lx0 = validW - 1;
        if (lx1 >= validW) lx1 = validW - 1;

        int top = ((int)row0[lx0] * fxInv + (int)row0[lx1] * fx) >> FP_SHIFT;
        int bot = ((int)row1[lx0] * fxInv + (int)row1[lx1] * fx) >> FP_SHIFT;
        uint8_t gray = (uint8_t)((top * fyInv + bot * fy) >> FP_SHIFT);

        const uint8_t dithered = quantize(gray, outX, outY);
        pw.writePixel(outX, dithered);
        if (caching) cw.writePixel(outX, dithered);
      }

      // Interior (no X boundary checks — lx0 and lx0+1 guaranteed in bounds)
      for (int dstX = safeXStart; dstX < safeXEnd; dstX++) {
        const int outX = cfgX + dstX;
        const int32_t srcFxFP = dstX * invScaleFPX;
        const int32_t fx = srcFxFP & FP_MASK;
        const int32_t fxInv = FP_ONE - fx;
        const int lx0 = (srcFxFP >> FP_SHIFT) - blockX;

        int top = ((int)row0[lx0] * fxInv + (int)row0[lx0 + 1] * fx) >> FP_SHIFT;
        int bot = ((int)row1[lx0] * fxInv + (int)row1[lx0 + 1] * fx) >> FP_SHIFT;
        uint8_t gray = (uint8_t)((top * fyInv + bot * fy) >> FP_SHIFT);

        const uint8_t dithered = quantize(gray, outX, outY);
        pw.writePixel(outX, dithered);
        if (caching) cw.writePixel(outX, dithered);
      }

      // Right edge (with X boundary clamping)
      for (int dstX = safeXEnd; dstX < dstXEnd; dstX++) {
        const int outX = cfgX + dstX;
        const int32_t srcFxFP = dstX * invScaleFPX;
        const int32_t fx = srcFxFP & FP_MASK;
        const int32_t fxInv = FP_ONE - fx;
        int lx0 = (srcFxFP >> FP_SHIFT) - blockX;
        int lx1 = lx0 + 1;
        if (lx0 >= validW) lx0 = validW - 1;
        if (lx1 >= validW) lx1 = validW - 1;

        int top = ((int)row0[lx0] * fxInv + (int)row0[lx1] * fx) >> FP_SHIFT;
        int bot = ((int)row1[lx0] * fxInv + (int)row1[lx1] * fx) >> FP_SHIFT;
        uint8_t gray = (uint8_t)((top * fyInv + bot * fy) >> FP_SHIFT);

        const uint8_t dithered = quantize(gray, outX, outY);
        pw.writePixel(outX, dithered);
        if (caching) cw.writePixel(outX, dithered);
      }
    }
    return 1;
  }

  // === Nearest-neighbor (downscale: fineScale < 1.0) ===
  for (int dstY = dstYStart; dstY < dstYEnd; dstY++) {
    const int outY = cfgY + dstY;
    pw.beginRow(outY);
    if (caching) cw.beginRow(outY, cacheOriginY);
    const int32_t srcFyFP = dstY * invScaleFPY;
    int ly = (srcFyFP >> FP_SHIFT) - blockY;
    if (ly < 0) ly = 0;
    if (ly >= blockH) ly = blockH - 1;
    const uint8_t* row = &pixels[ly * stride];

    for (int dstX = dstXStart; dstX < dstXEnd; dstX++) {
      const int outX = cfgX + dstX;
      const int32_t srcFxFP = dstX * invScaleFPX;
      int lx = (srcFxFP >> FP_SHIFT) - blockX;
      if (lx < 0) lx = 0;
      if (lx >= validW) lx = validW - 1;
      uint8_t gray = row[lx];

      const uint8_t dithered = quantize(gray, outX, outY);
      pw.writePixel(outX, dithered);
      if (caching) cw.writePixel(outX, dithered);
    }
  }

  return 1;
}

}  // namespace

bool JpegToFramebufferConverter::getDimensionsStatic(const std::string& imagePath, ImageDimensions& out) {
  HeapObject<JPEGDEC> jpeg;
  if (!initJpegDecoder(jpeg, imagePath.c_str())) {
    LOG_ERR("JPG", "Failed to allocate JPEG decoder for dimensions");
    return false;
  }

  // JPEGDEC does not close a file when JPEGInit rejects a malformed header,
  // and close() is not idempotent. Keep exactly one close after every attempt.
  const auto closeJpeg = ScopedCleanup{[&jpeg] { jpeg->close(); }};
  int rc = jpeg->open(imagePath.c_str(), jpegOpen, jpegClose, jpegRead, jpegSeek, nullptr);
  if (rc != 1) {
    LOG_ERR("JPG", "Failed to open JPEG for dimensions (err=%d): %s", jpeg->getLastError(), imagePath.c_str());
    return false;
  }

  out.width = jpeg->getWidth();
  out.height = jpeg->getHeight();

  return true;
}

JpegToFramebufferConverter::DecodeReport JpegToFramebufferConverter::lastReport;

JpegToFramebufferConverter::MappedResult JpegToFramebufferConverter::decodeProgressiveMapped(
    const std::string& imagePath, GfxRenderer& renderer, const RenderConfig& config) {
  // The coefficient store lives in PSRAM only; boards without it keep the 1/8 decode.
  if (!psramHeapAvailable()) return MappedResult::Fallback;
  ProgressiveSource source;
  if (!source.open(imagePath, config)) return MappedResult::Fallback;
  uint16_t srcWidth = 0, srcHeight = 0;
  uint8_t hmax = 1, vmax = 1;
  // Baseline files (and unreadable ones, which JPEGDEC then reports) stop here.
  if (freeink::ProgressiveJpeg::probe(ProgressiveSource::read, &source, &srcWidth, &srcHeight, &hmax, &vmax) !=
      freeink::ProgressiveJpeg::Status::Ok) {
    return MappedResult::Fallback;
  }
  int destWidth = 0, destHeight = 0;
  float targetScale = 1.0f;
  if (!validateImageDimensions(srcWidth, srcHeight, "JPEG", MAX_JPEG_SOURCE_WIDTH) ||
      !destinationSize(srcWidth, srcHeight, config, destWidth, destHeight, targetScale)) {
    return MappedResult::Fallback;
  }

  // The coefficient store must fit the largest free PSRAM block and leave the
  // reader's PSRAM reserve: otherwise decode at a smaller scale.
  int denom = mappedDecodeScale(srcWidth, srcHeight, destWidth, destHeight);
  size_t store = freeink::ProgressiveJpeg::storeBytes(srcWidth, srcHeight, hmax, vmax, denom);
  while (denom < 8 && (store == 0 || !MemoryBudget::canAllocatePsram(store))) {
    denom *= 2;
    store = freeink::ProgressiveJpeg::storeBytes(srcWidth, srcHeight, hmax, vmax, denom);
  }
  // At 1/8 the SDK decoder gives the block means, which JPEGDEC reads too.
  if (denom >= 8) return MappedResult::Fallback;

  auto decoder = makeUniqueNoThrow<freeink::ProgressiveJpeg>();
  if (!decoder || !source.rewind()) return MappedResult::Fallback;
  const auto begun = decoder->begin(ProgressiveSource::read, &source, static_cast<uint8_t>(denom));
  if (begun != freeink::ProgressiveJpeg::Status::Ok) {
    LOG_ERR("JPG", "Progressive decoder refused %s at 1/%d (status %d); using 1/8", imagePath.c_str(), denom,
            static_cast<int>(begun));
    return MappedResult::Fallback;
  }
  const int scaledWidth = decoder->outWidth();
  const int scaledHeight = decoder->outHeight();
  const auto heap = MemoryBudget::snapshot();
  if (!ImageToneMapping::admits(scaledWidth, scaledHeight, destWidth, destHeight, heap.freeHeap, heap.maxAllocHeap)) {
    return MappedResult::Fallback;
  }

  JpegContext ctx;
  ctx.renderer = &renderer;
  ctx.config = &config;
  ctx.screenWidth = renderer.getScreenWidth();
  ctx.screenHeight = renderer.getScreenHeight();
  auto mapper = makeUniqueNoThrow<freeink::ImageToneMapper>();
  if (!mapper || !ImageToneMapping::begin(*mapper, scaledWidth, scaledHeight, destWidth, destHeight,
                                          config.finalMonochrome, config.panelLevels, mappedJpegRow, &ctx)) {
    LOG_ERR("JPG", "Tone mapper OOM for progressive %s; using 1/8", imagePath.c_str());
    return MappedResult::Fallback;
  }
  // The mapper emits one finished row at a time, in order.
  if (!ctx.cache.begin(config.cachePath, destWidth, destHeight, config.x, config.y, 1)) {
    return MappedResult::Fallback;
  }
  ctx.caching = true;

  const uint32_t started = millis();
  ProgressiveRows rows{&ctx, mapper.get()};
  const auto status = source.rewind() ? decoder->decode(ProgressiveSource::read, &source, ProgressiveRows::row, &rows)
                                      : freeink::ProgressiveJpeg::Status::IoError;
  // The SDK decoder draws what a truncated file holds, and takes a card error for one.
  if (status != freeink::ProgressiveJpeg::Status::Ok || !ctx.caching || jpegCardReadFailed) {
    LOG_ERR("JPG", "Progressive decode of %s at 1/%d failed (status %d, cache %d, card error %d)", imagePath.c_str(),
            denom, static_cast<int>(status), ctx.caching, jpegCardReadFailed);
    ctx.cache.abort();
    return MappedResult::Fallback;
  }
  mapper->finish();
  if (!ctx.cache.finalize()) {
    LOG_ERR("JPG", "Progressive image cache failed for %s; using 1/8", imagePath.c_str());
    return MappedResult::Fallback;
  }
  lastReport = {static_cast<uint8_t>(denom), true, true, millis() - started};
  LOG_INF("JPG", "Progressive %ux%u decoded at 1/%d (%dx%d, store %u B) to %dx%d in %u ms", srcWidth, srcHeight, denom,
          scaledWidth, scaledHeight, static_cast<unsigned>(store), destWidth, destHeight,
          static_cast<unsigned>(lastReport.decodeMs));
  return MappedResult::Done;
}

bool JpegToFramebufferConverter::decodeToFramebuffer(const std::string& imagePath, GfxRenderer& renderer,
                                                     const RenderConfig& config) {
  // Cached BW decodes may go through the tone mapper (area average + error
  // diffusion); the gray passes then replay those exact levels from the cache.
  lastReport = {};
  const bool mayMap = ImageToneMapping::mayMap(config.useDithering, renderer.getRenderMode() == GfxRenderer::BW,
                                               !config.cachePath.empty());
  jpegCardReadFailed = false;
  if (mayMap && decodeProgressiveMapped(imagePath, renderer, config) == MappedResult::Done) {
    return true;
  }
  if (jpegCardReadFailed) {
    LOG_ERR("JPG", "Card read error in %s", imagePath.c_str());
    return false;
  }

  HeapObject<JPEGDEC> jpeg;
  if (!initJpegDecoder(jpeg, imagePath.c_str())) {
    LOG_ERR("JPG", "Failed to allocate JPEG decoder");
    return false;
  }

  JpegContext ctx;
  ctx.renderer = &renderer;
  ctx.config = &config;
  ctx.screenWidth = renderer.getScreenWidth();
  ctx.screenHeight = renderer.getScreenHeight();

  // Keep exactly one close after every attempted open, including malformed
  // JPEGs where JPEGDEC returns from JPEGInit without closing its file handle.
  const auto closeJpeg = ScopedCleanup{[&jpeg] { jpeg->close(); }};
  int rc = config.sourceData ? jpeg->openRAM(const_cast<uint8_t*>(config.sourceData),
                                             static_cast<int>(config.sourceSize), jpegDrawCallback)
                             : jpeg->open(imagePath.c_str(), jpegOpen, jpegClose, jpegRead, jpegSeek, jpegDrawCallback);
  if (rc != 1) {
    LOG_ERR("JPG", "Failed to open JPEG (err=%d): %s", jpeg->getLastError(), imagePath.c_str());
    return false;
  }

  // JPEGDEC leaves the fourth component of a CMYK picture in the stream and draws noise.
  if (jpeg->getBpp() > 24) {
    warnUnsupportedFeature("CMYK JPEG", imagePath);
    return false;
  }

  int srcWidth = jpeg->getWidth();
  int srcHeight = jpeg->getHeight();

  if (srcWidth <= 0 || srcHeight <= 0) {
    LOG_ERR("JPG", "Invalid JPEG dimensions: %dx%d", srcWidth, srcHeight);
    return false;
  }

  if (!validateImageDimensions(srcWidth, srcHeight, "JPEG", MAX_JPEG_SOURCE_WIDTH)) {
    return false;
  }

  bool isProgressive = jpeg->getJPEGType() == JPEG_MODE_PROGRESSIVE;
  if (isProgressive) {
    LOG_INF("JPG", "Progressive JPEG detected - decoding DC coefficients only (lower quality)");
  }

  int destWidth, destHeight;
  float targetScale;
  if (!destinationSize(srcWidth, srcHeight, config, destWidth, destHeight, targetScale)) {
    LOG_ERR("JPG", "Degenerate output dimensions %dx%d for %s, skipping render", destWidth, destHeight,
            imagePath.c_str());
    return false;
  }

  // Mapped decode: JPEGDEC's DCT scaling down to two source pixels per output
  // pixel, then the area average. Progressive files here take JPEGDEC's DC
  // decode (1/8): the SDK decoder above declined them.
  const int mappedDenom = isProgressive ? 8 : mappedDecodeScale(srcWidth, srcHeight, destWidth, destHeight);
  const int mappedWidth = (srcWidth + mappedDenom - 1) / mappedDenom;
  const int mappedHeight = (srcHeight + mappedDenom - 1) / mappedDenom;
  const auto heap = MemoryBudget::snapshot();
  MappedScratch scratch;
  // JPEGDEC hands over at most one MCU row (16 rows, scaled) per block.
  const int mappedBandRows = 16 / mappedDenom;
  const bool mapped =
      mayMap &&
      ImageToneMapping::admits(mappedWidth, mappedHeight, destWidth, destHeight, heap.freeHeap, heap.maxAllocHeap) &&
      allocateMappedScratch(scratch, static_cast<size_t>(mappedWidth) * mappedBandRows);

  // Choose JPEGDEC built-in scaling for coarse downscaling.
  // Progressive JPEGs: JPEGDEC forces JPEG_SCALE_EIGHTH internally (DC-only
  // decode produces 1/8 resolution). We must match this to avoid the if/else
  // priority chain in DecodeJPEG selecting a different scale.
  int jpegScaleOption;
  int jpegScaleDenom;
  if (mapped) {
    jpegScaleDenom = mappedDenom;
    jpegScaleOption = jpegScaleOptionFor(mappedDenom);
  } else if (isProgressive) {
    jpegScaleOption = JPEG_SCALE_EIGHTH;
    jpegScaleDenom = 8;
  } else {
    jpegScaleDenom = chooseJpegScale(targetScale, jpegScaleOption);
  }

  ctx.scaledSrcWidth = (srcWidth + jpegScaleDenom - 1) / jpegScaleDenom;
  ctx.scaledSrcHeight = (srcHeight + jpegScaleDenom - 1) / jpegScaleDenom;
  ctx.dstWidth = destWidth;
  ctx.dstHeight = destHeight;
  if (ctx.scaledSrcWidth <= 0 || ctx.scaledSrcHeight <= 0) {
    LOG_ERR("JPG", "Invalid scaled JPEG dimensions: src=%dx%d scaled=%dx%d dst=%dx%d", srcWidth, srcHeight,
            ctx.scaledSrcWidth, ctx.scaledSrcHeight, destWidth, destHeight);
    return false;
  }

  ctx.fineScaleFPX = (int32_t)((int64_t)destWidth * FP_ONE / ctx.scaledSrcWidth);
  ctx.fineScaleFPY = (int32_t)((int64_t)destHeight * FP_ONE / ctx.scaledSrcHeight);
  ctx.invScaleFPX = (int32_t)((int64_t)ctx.scaledSrcWidth * FP_ONE / destWidth);
  ctx.invScaleFPY = (int32_t)((int64_t)ctx.scaledSrcHeight * FP_ONE / destHeight);

  // Set pixel type to 8-bit grayscale (must be after open())
  jpeg->setPixelType(EIGHT_BIT_GRAYSCALE);
  jpeg->setUserPointer(&ctx);

  // JPEGDEC scales the MCU height before issuing draw callbacks. In eighth
  // scale (including progressive DC), at most two source rows arrive at once.
  // The tone mapper emits one finished row at a time.
  ctx.caching = !config.cachePath.empty();
  if (ctx.caching) {
    const int maxBlockRows = 16 / jpegScaleDenom;
    // Keep slack for rounding and the final block ending at the exact destination height.
    const int maxBlockDstRows =
        mapped ? 1 : static_cast<int>((int64_t{maxBlockRows} * ctx.fineScaleFPY) >> FP_SHIFT) + 2;
    if (!ctx.cache.begin(config.cachePath, destWidth, destHeight, config.x, config.y, maxBlockDstRows)) {
      LOG_ERR("JPG", "Failed to start cache stream, continuing without caching");
      ctx.caching = false;
    }
  }
  // A mapped image must reach its cache: the gray passes replay it.
  if (mapped && ctx.caching &&
      ImageToneMapping::begin(*scratch.mapper, ctx.scaledSrcWidth, ctx.scaledSrcHeight, destWidth, destHeight,
                              config.finalMonochrome, config.panelLevels, mappedJpegRow, &ctx)) {
    ctx.toneMapper = scratch.mapper.get();
    ctx.band = scratch.band.get();
    ctx.bandRows = mappedBandRows;
  } else if (mapped) {
    LOG_ERR("JPG", "Tone mapper unavailable for %s; using ordered dithering", imagePath.c_str());
    if (ctx.caching) {
      // Its band was planned for one row at a time; restart it for blocks.
      ctx.cache.abort();
      ctx.caching = false;
    }
  }

  ctx.lastYieldMs = millis();
  const uint32_t decodeStarted = millis();
  rc = jpeg->decode(0, 0, jpegScaleOption);
  lastReport = {static_cast<uint8_t>(jpegScaleDenom), false, ctx.toneMapper != nullptr, millis() - decodeStarted};
  if (lastReport.mapped) {
    // Once per image and cache: the figure the A4 timing check reads.
    LOG_INF("JPG", "Decoded %ux%u at 1/%d to %dx%d (mapped, ok=%d) in %u ms", static_cast<unsigned>(srcWidth),
            static_cast<unsigned>(srcHeight), jpegScaleDenom, destWidth, destHeight, rc == 1,
            static_cast<unsigned>(lastReport.decodeMs));
  } else {
    LOG_DBG("JPG", "Decoded %s: ok=%d scale=1/%d mapped=0 time=%ums", imagePath.c_str(), rc == 1, jpegScaleDenom,
            static_cast<unsigned>(lastReport.decodeMs));
  }

  if (rc == 1 && ctx.toneMapper) {
    // Never cache a partially accumulated image if the decoder ended early.
    if (ctx.nextSourceY == ctx.scaledSrcHeight && ctx.caching) {
      ctx.toneMapper->finish();
    } else {
      LOG_ERR("JPG", "Mapped decode ended at row %d of %d (cache %d)", ctx.nextSourceY, ctx.scaledSrcHeight,
              ctx.caching);
      rc = 0;
    }
  }

  if (rc == 1 && jpegCardReadFailed) {
    LOG_ERR("JPG", "Card read error in %s", imagePath.c_str());
    rc = 0;
  }

  if (rc != 1) {
    LOG_ERR("JPG", "Decode failed (rc=%d, lastError=%d)", rc, jpeg->getLastError());
    if (ctx.caching) ctx.cache.abort();
    return false;
  }

  // Finalize the streamed cache file. Note: a flush failure mid-decode clears
  // ctx.caching (the partial file is dropped), so re-read the flag here.
  const bool cacheComplete = ctx.caching && ctx.cache.finalize();
  if (ctx.toneMapper && !cacheComplete) {
    LOG_ERR("JPG", "Mapped image cache failed; dropping incomplete image");
    ctx.cache.abort();
    return false;
  }

  return true;
}

bool JpegToFramebufferConverter::supportsFormat(const std::string& extension) {
  return FsHelpers::hasJpgExtension(extension);
}
