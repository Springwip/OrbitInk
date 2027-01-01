#include "PngToBmpConverter.h"

#include <HalDisplay.h>
#include <HalStorage.h>
#include <InflateStream.h>
#include <Logging.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>

#include "BitmapHelpers.h"
#include "Memory.h"

// Set when the last conversion failed because of the image itself (see lastFailureWasBadImage).
static bool gPngToBmpConverterBadImage = false;
static bool gPngToBmpConverterCardFailed = false;

// ============================================================================
// IMAGE PROCESSING OPTIONS - Same as JpegToBmpConverter for consistency
// ============================================================================
constexpr bool USE_8BIT_OUTPUT = false;
constexpr bool USE_ATKINSON = true;
constexpr bool USE_FLOYD_STEINBERG = false;
constexpr bool USE_PRESCALE = true;
// ============================================================================

// BMP writing helpers (same as JpegToBmpConverter)
inline void write16(Print& out, const uint16_t value) {
  out.write(value & 0xFF);
  out.write((value >> 8) & 0xFF);
}

inline void write32(Print& out, const uint32_t value) {
  out.write(value & 0xFF);
  out.write((value >> 8) & 0xFF);
  out.write((value >> 16) & 0xFF);
  out.write((value >> 24) & 0xFF);
}

inline void write32Signed(Print& out, const int32_t value) {
  out.write(value & 0xFF);
  out.write((value >> 8) & 0xFF);
  out.write((value >> 16) & 0xFF);
  out.write((value >> 24) & 0xFF);
}

// Paeth predictor function per PNG spec
inline uint8_t paethPredictor(uint8_t a, uint8_t b, uint8_t c) {
  int p = static_cast<int>(a) + b - c;
  int pa = p > a ? p - a : a - p;
  int pb = p > b ? p - b : b - p;
  int pc = p > c ? p - c : c - p;
  if (pa <= pb && pa <= pc) return a;
  if (pb <= pc) return b;
  return c;
}

namespace {
// PNG constants
uint8_t PNG_SIGNATURE[8] = {137, 80, 78, 71, 13, 10, 26, 10};

// PNG color types
enum PngColorType : uint8_t {
  PNG_COLOR_GRAYSCALE = 0,
  PNG_COLOR_RGB = 2,
  PNG_COLOR_PALETTE = 3,
  PNG_COLOR_GRAYSCALE_ALPHA = 4,
  PNG_COLOR_RGBA = 6,
};

// PNG filter types
enum PngFilter : uint8_t {
  PNG_FILTER_NONE = 0,
  PNG_FILTER_SUB = 1,
  PNG_FILTER_UP = 2,
  PNG_FILTER_AVERAGE = 3,
  PNG_FILTER_PAETH = 4,
};

void yieldDuringDecode(uint8_t& rowsSinceYield) {
  if (++rowsSinceYield < 8) return;
  rowsSinceYield = 0;
  vTaskDelay(1);
}

bool isValidBitDepth(const uint8_t colorType, const uint8_t bitDepth) {
  if (bitDepth == 8) return true;
  if (bitDepth == 16) return colorType != PNG_COLOR_PALETTE;
  return (colorType == PNG_COLOR_GRAYSCALE || colorType == PNG_COLOR_PALETTE) &&
         (bitDepth == 1 || bitDepth == 2 || bitDepth == 4);
}

// A card that fails mid-picture is not the picture's fault.
int readCard(FsFile& file, void* out, const size_t count) {
  const int got = file.read(out, count);
  if (got < 0) gPngToBmpConverterCardFailed = true;
  return got;
}

// Read a big-endian 32-bit value from file
bool readBE32(FsFile& file, uint32_t& value) {
  uint8_t buf[4];
  if (readCard(file, buf, 4) != 4) return false;
  value = (static_cast<uint32_t>(buf[0]) << 24) | (static_cast<uint32_t>(buf[1]) << 16) |
          (static_cast<uint32_t>(buf[2]) << 8) | buf[3];
  return true;
}

void writeBmpHeader8bit(Print& bmpOut, const int width, const int height) {
  const int bytesPerRow = (width + 3) / 4 * 4;
  const int imageSize = bytesPerRow * height;
  const uint32_t paletteSize = 256 * 4;
  const uint32_t fileSize = 14 + 40 + paletteSize + imageSize;

  bmpOut.write('B');
  bmpOut.write('M');
  write32(bmpOut, fileSize);
  write32(bmpOut, 0);
  write32(bmpOut, 14 + 40 + paletteSize);

  write32(bmpOut, 40);
  write32Signed(bmpOut, width);
  write32Signed(bmpOut, -height);
  write16(bmpOut, 1);
  write16(bmpOut, 8);
  write32(bmpOut, 0);
  write32(bmpOut, imageSize);
  write32(bmpOut, 2835);
  write32(bmpOut, 2835);
  write32(bmpOut, 256);
  write32(bmpOut, 256);

  for (int i = 0; i < 256; i++) {
    bmpOut.write(static_cast<uint8_t>(i));
    bmpOut.write(static_cast<uint8_t>(i));
    bmpOut.write(static_cast<uint8_t>(i));
    bmpOut.write(static_cast<uint8_t>(0));
  }
}

void writeCoverBmpHeader(Print& bmpOut, const int width, const int height) {
  constexpr int colors = 1 << kCoverBits;
  constexpr uint32_t headerSize = 54 + colors * 4;
  const int bytesPerRow = coverRowBytes(width);
  const int imageSize = bytesPerRow * height;
  const uint32_t fileSize = headerSize + imageSize;

  bmpOut.write('B');
  bmpOut.write('M');
  write32(bmpOut, fileSize);
  write32(bmpOut, 0);
  write32(bmpOut, headerSize);

  write32(bmpOut, 40);
  write32Signed(bmpOut, width);
  write32Signed(bmpOut, -height);
  write16(bmpOut, 1);
  write16(bmpOut, kCoverBits);
  write32(bmpOut, 0);
  write32(bmpOut, imageSize);
  write32(bmpOut, 2835);
  write32(bmpOut, 2835);
  write32(bmpOut, colors);
  write32(bmpOut, colors);

  for (int i = 0; i < colors; i++) {
    const auto gray = static_cast<uint8_t>(i * 255 / (colors - 1));
    bmpOut.write(gray);
    bmpOut.write(gray);
    bmpOut.write(gray);
    bmpOut.write(static_cast<uint8_t>(0));
  }
}

void writeBmpHeader2bit(Print& bmpOut, const int width, const int height) {
  const int bytesPerRow = (width * 2 + 31) / 32 * 4;
  const int imageSize = bytesPerRow * height;
  const uint32_t fileSize = 70 + imageSize;

  bmpOut.write('B');
  bmpOut.write('M');
  write32(bmpOut, fileSize);
  write32(bmpOut, 0);
  write32(bmpOut, 70);

  write32(bmpOut, 40);
  write32Signed(bmpOut, width);
  write32Signed(bmpOut, -height);
  write16(bmpOut, 1);
  write16(bmpOut, 2);
  write32(bmpOut, 0);
  write32(bmpOut, imageSize);
  write32(bmpOut, 2835);
  write32(bmpOut, 2835);
  write32(bmpOut, 4);
  write32(bmpOut, 4);

  uint8_t palette[16] = {0x00, 0x00, 0x00, 0x00, 0x55, 0x55, 0x55, 0x00,
                         0xAA, 0xAA, 0xAA, 0x00, 0xFF, 0xFF, 0xFF, 0x00};
  for (const uint8_t i : palette) {
    bmpOut.write(i);
  }
}

struct OutputGeometry {
  int outWidth;
  int outHeight;
  uint32_t scaleX_fp;
  uint32_t scaleY_fp;
  uint32_t srcXOffset_fp;
  uint32_t srcYOffset_fp;
  bool needsScaling;
};

static uint32_t fpPerOutputPixel(const uint64_t srcSpan_fp, const int outPixels) {
  if (outPixels <= 0) return 65536;
  const uint64_t value = srcSpan_fp / static_cast<uint64_t>(outPixels);
  if (value == 0) return 1;
  if (value > UINT32_MAX) return UINT32_MAX;
  return static_cast<uint32_t>(value);
}

static OutputGeometry calculateOutputGeometry(const int srcWidth, const int srcHeight, const int targetWidth,
                                              const int targetHeight, const bool crop) {
  OutputGeometry geometry{srcWidth, srcHeight, 65536, 65536, 0, 0, false};
  if (targetWidth <= 0 || targetHeight <= 0 || srcWidth <= 0 || srcHeight <= 0) {
    return geometry;
  }

  if (crop) {
    geometry.outWidth = targetWidth;
    geometry.outHeight = targetHeight;

    const uint64_t srcWidth_fp = static_cast<uint64_t>(srcWidth) << 16;
    const uint64_t srcHeight_fp = static_cast<uint64_t>(srcHeight) << 16;
    uint64_t cropWidth_fp = srcWidth_fp;
    uint64_t cropHeight_fp = srcHeight_fp;
    const int64_t sourceVsTarget =
        static_cast<int64_t>(srcWidth) * targetHeight - static_cast<int64_t>(targetWidth) * srcHeight;

    if (sourceVsTarget > 0) {
      cropWidth_fp = (static_cast<uint64_t>(targetWidth) * static_cast<uint64_t>(srcHeight) << 16) / targetHeight;
      if (cropWidth_fp > srcWidth_fp) cropWidth_fp = srcWidth_fp;
      geometry.srcXOffset_fp = static_cast<uint32_t>((srcWidth_fp - cropWidth_fp) / 2);
    } else if (sourceVsTarget < 0) {
      cropHeight_fp = (static_cast<uint64_t>(targetHeight) * static_cast<uint64_t>(srcWidth) << 16) / targetWidth;
      if (cropHeight_fp > srcHeight_fp) cropHeight_fp = srcHeight_fp;
      geometry.srcYOffset_fp = static_cast<uint32_t>((srcHeight_fp - cropHeight_fp) / 2);
    }

    geometry.scaleX_fp = fpPerOutputPixel(cropWidth_fp, targetWidth);
    geometry.scaleY_fp = fpPerOutputPixel(cropHeight_fp, targetHeight);
    geometry.needsScaling = srcWidth != targetWidth || srcHeight != targetHeight || geometry.srcXOffset_fp != 0 ||
                            geometry.srcYOffset_fp != 0;
    return geometry;
  }

  if (srcWidth != targetWidth || srcHeight != targetHeight) {
    const float scaleToFitWidth = static_cast<float>(targetWidth) / srcWidth;
    const float scaleToFitHeight = static_cast<float>(targetHeight) / srcHeight;
    const float scale = (scaleToFitWidth < scaleToFitHeight) ? scaleToFitWidth : scaleToFitHeight;

    geometry.outWidth = static_cast<int>(srcWidth * scale);
    geometry.outHeight = static_cast<int>(srcHeight * scale);
    if (geometry.outWidth < 1) geometry.outWidth = 1;
    if (geometry.outHeight < 1) geometry.outHeight = 1;

    geometry.scaleX_fp = fpPerOutputPixel(static_cast<uint64_t>(srcWidth) << 16, geometry.outWidth);
    geometry.scaleY_fp = fpPerOutputPixel(static_cast<uint64_t>(srcHeight) << 16, geometry.outHeight);
    geometry.needsScaling = true;
  }

  return geometry;
}

static bool shouldContainAdaptive(const int srcWidth, const int srcHeight, const int targetWidth,
                                  const int targetHeight) {
  if (srcWidth <= 0 || srcHeight <= 0 || targetWidth <= 0 || targetHeight <= 0) {
    return false;
  }

  constexpr int64_t kAspectTolerancePercent = 18;
  const int64_t sourceScaledToTargetHeight = static_cast<int64_t>(srcWidth) * targetHeight;
  const int64_t targetScaledToSourceHeight = static_cast<int64_t>(targetWidth) * srcHeight;
  const int64_t diff = sourceScaledToTargetHeight > targetScaledToSourceHeight
                           ? sourceScaledToTargetHeight - targetScaledToSourceHeight
                           : targetScaledToSourceHeight - sourceScaledToTargetHeight;
  return diff * 100 > targetScaledToSourceHeight * kAspectTolerancePercent;
}
}  // namespace

// Context for streaming PNG decompression
struct PngDecodeContext {
  InflateStream reader;
  FsFile* file;

  // PNG image properties
  uint32_t width;
  uint32_t height;
  uint8_t bitDepth;
  uint8_t colorType;
  uint8_t bytesPerPixel;  // after expanding sub-byte depths
  uint32_t rawRowBytes;   // bytes per raw row (without filter byte)

  // Scanline buffers
  uint8_t* currentRow;   // current defiltered scanline
  uint8_t* previousRow;  // previous defiltered scanline

  // Chunk reading state
  uint32_t chunkBytesRemaining;  // bytes left in current IDAT chunk
  bool idatFinished;             // no more IDAT chunks

  // File read buffer for feeding the inflate stream
  uint8_t readBuf[2048];

  // Palette for indexed color (type 3)
  uint8_t palette[256 * 3];
  int paletteSize;

  // The one transparent color of a grayscale or RGB picture (tRNS), as its pixels store it;
  // below 8 bits, the gray it expands to.
  bool hasTransparentColor;
  uint8_t transparentColor[6];
};

// Read the next IDAT chunk header, skipping non-IDAT chunks
// Returns true if an IDAT chunk was found
static bool findNextIdatChunk(PngDecodeContext& ctx) {
  while (true) {
    uint32_t chunkLen;
    if (!readBE32(*ctx.file, chunkLen)) return false;

    uint8_t chunkType[4];
    if (readCard(*ctx.file, chunkType, 4) != 4) return false;

    if (memcmp(chunkType, "IDAT", 4) == 0) {
      ctx.chunkBytesRemaining = chunkLen;
      return true;
    }

    // Skip this chunk's data + 4-byte CRC
    // Use seek to skip efficiently
    if (!ctx.file->seekCur(chunkLen + 4)) return false;

    // If we hit IEND, there are no more chunks
    if (memcmp(chunkType, "IEND", 4) == 0) {
      return false;
    }
  }
}

// Fill callback: reads the next batch of IDAT data from the file
static size_t pngIdatFillCallback(void* vctx, const uint8_t** data) {
  auto* ctx = static_cast<PngDecodeContext*>(vctx);

  if (ctx->idatFinished) return 0;

  // Skip 4-byte CRC and find next IDAT chunk when current chunk is exhausted
  while (ctx->chunkBytesRemaining == 0) {
    if (!ctx->file->seekCur(4)) {  // skip 4-byte CRC of previous IDAT
      ctx->idatFinished = true;
      return 0;
    }
    if (!findNextIdatChunk(*ctx)) {
      ctx->idatFinished = true;
      return 0;
    }
  }

  // Read from current IDAT chunk into the read buffer
  size_t toRead = sizeof(ctx->readBuf);
  if (toRead > ctx->chunkBytesRemaining) toRead = ctx->chunkBytesRemaining;

  const int bytesRead = readCard(*ctx->file, ctx->readBuf, toRead);
  if (bytesRead <= 0) {
    ctx->idatFinished = true;
    return 0;
  }

  ctx->chunkBytesRemaining -= bytesRead;
  *data = ctx->readBuf;
  return static_cast<size_t>(bytesRead);
}

// Decode one scanline: decompress filter byte + raw bytes, then unfilter
static bool decodeScanline(PngDecodeContext& ctx) {
  // Decompress filter byte
  uint8_t filterType;
  if (!ctx.reader.read(&filterType, 1)) return false;

  // Decompress raw row data into currentRow
  if (!ctx.reader.read(ctx.currentRow, ctx.rawRowBytes)) return false;

  // Apply reverse filter
  const int bpp = ctx.bytesPerPixel;

  switch (filterType) {
    case PNG_FILTER_NONE:
      break;

    case PNG_FILTER_SUB:
      for (uint32_t i = bpp; i < ctx.rawRowBytes; i++) {
        ctx.currentRow[i] += ctx.currentRow[i - bpp];
      }
      break;

    case PNG_FILTER_UP:
      for (uint32_t i = 0; i < ctx.rawRowBytes; i++) {
        ctx.currentRow[i] += ctx.previousRow[i];
      }
      break;

    case PNG_FILTER_AVERAGE:
      for (uint32_t i = 0; i < ctx.rawRowBytes; i++) {
        uint8_t a = (i >= static_cast<uint32_t>(bpp)) ? ctx.currentRow[i - bpp] : 0;
        uint8_t b = ctx.previousRow[i];
        ctx.currentRow[i] += (a + b) / 2;
      }
      break;

    case PNG_FILTER_PAETH:
      for (uint32_t i = 0; i < ctx.rawRowBytes; i++) {
        uint8_t a = (i >= static_cast<uint32_t>(bpp)) ? ctx.currentRow[i - bpp] : 0;
        uint8_t b = ctx.previousRow[i];
        uint8_t c = (i >= static_cast<uint32_t>(bpp)) ? ctx.previousRow[i - bpp] : 0;
        ctx.currentRow[i] += paethPredictor(a, b, c);
      }
      break;

    default:
      LOG_ERR("PNG", "Unknown filter type: %d", filterType);
      return false;
  }

  return true;
}

// BT.601, as JPEG and the other decoders weigh colors: a cover looks the same in both formats.
static uint8_t luma(const int red, const int green, const int blue) {
  return static_cast<uint8_t>((red * 77 + green * 150 + blue * 29) >> 8);
}

// Batch-convert an entire scanline to grayscale.
// Branches once on colorType/bitDepth, then runs a tight loop for the whole row.
static void convertScanlineToGray(const PngDecodeContext& ctx, uint8_t* grayRow) {
  const uint8_t* src = ctx.currentRow;
  const uint32_t w = ctx.width;

  switch (ctx.colorType) {
    case PNG_COLOR_GRAYSCALE:
      if (ctx.bitDepth == 8) {
        memcpy(grayRow, src, w);
      } else if (ctx.bitDepth == 16) {
        for (uint32_t x = 0; x < w; x++) grayRow[x] = src[x * 2];
      } else {
        const int ppb = 8 / ctx.bitDepth;
        const uint8_t mask = (1 << ctx.bitDepth) - 1;
        for (uint32_t x = 0; x < w; x++) {
          int shift = (ppb - 1 - (x % ppb)) * ctx.bitDepth;
          grayRow[x] = (src[x / ppb] >> shift & mask) * 255 / mask;
        }
      }
      break;

    case PNG_COLOR_RGB:
      if (ctx.bitDepth == 8) {
        // Fast path: most common EPUB cover format
        for (uint32_t x = 0; x < w; x++) {
          const uint8_t* p = src + x * 3;
          grayRow[x] = luma(p[0], p[1], p[2]);
        }
      } else {
        for (uint32_t x = 0; x < w; x++) {
          grayRow[x] = luma(src[x * 6], src[x * 6 + 2], src[x * 6 + 4]);
        }
      }
      break;

    case PNG_COLOR_PALETTE: {
      const int ppb = 8 / ctx.bitDepth;
      const uint8_t mask = (1 << ctx.bitDepth) - 1;
      const uint8_t* pal = ctx.palette;
      const int palSize = ctx.paletteSize;
      for (uint32_t x = 0; x < w; x++) {
        int shift = (ppb - 1 - (x % ppb)) * ctx.bitDepth;
        uint8_t idx = (src[x / ppb] >> shift) & mask;
        if (idx >= palSize) idx = 0;
        grayRow[x] = luma(pal[idx * 3], pal[idx * 3 + 1], pal[idx * 3 + 2]);
      }
      break;
    }

    case PNG_COLOR_GRAYSCALE_ALPHA:
      if (ctx.bitDepth == 8) {
        for (uint32_t x = 0; x < w; x++) grayRow[x] = src[x * 2];
      } else {
        for (uint32_t x = 0; x < w; x++) grayRow[x] = src[x * 4];
      }
      break;

    case PNG_COLOR_RGBA:
      if (ctx.bitDepth == 8) {
        for (uint32_t x = 0; x < w; x++) {
          const uint8_t* p = src + x * 4;
          grayRow[x] = luma(p[0], p[1], p[2]);
        }
      } else {
        for (uint32_t x = 0; x < w; x++) {
          grayRow[x] = luma(src[x * 8], src[x * 8 + 2], src[x * 8 + 4]);
        }
      }
      break;

    default:
      memset(grayRow, 128, w);
      break;
  }
}

static uint8_t overWhite(const uint8_t gray, const uint8_t alpha) {
  return static_cast<uint8_t>(255 - (255 - gray) * alpha / 255);
}

static void setTransparentColor(PngDecodeContext& ctx, const uint8_t* chunk) {
  ctx.hasTransparentColor = true;
  if (ctx.bitDepth == 16) {
    memcpy(ctx.transparentColor, chunk, ctx.bytesPerPixel);
  } else if (ctx.bitDepth == 8) {
    for (int i = 0; i < ctx.bytesPerPixel; i++) ctx.transparentColor[i] = chunk[i * 2 + 1];
  } else {
    const int mask = (1 << ctx.bitDepth) - 1;
    ctx.transparentColor[0] = static_cast<uint8_t>((chunk[1] & mask) * 255 / mask);
  }
}

// The row's transparent parts over white; a palette's alpha is already in its colors.
static void blendRowOverWhite(const PngDecodeContext& ctx, uint8_t* grayRow) {
  if (ctx.hasTransparentColor) {
    const uint8_t* pixels = ctx.bitDepth < 8 ? grayRow : ctx.currentRow;
    for (uint32_t x = 0; x < ctx.width; x++) {
      if (memcmp(pixels + x * ctx.bytesPerPixel, ctx.transparentColor, ctx.bytesPerPixel) == 0) grayRow[x] = 255;
    }
    return;
  }
  if (ctx.colorType != PNG_COLOR_GRAYSCALE_ALPHA && ctx.colorType != PNG_COLOR_RGBA) return;
  const int sampleBytes = ctx.bitDepth / 8;
  const uint8_t* alpha = ctx.currentRow + ctx.bytesPerPixel - sampleBytes;
  for (uint32_t x = 0; x < ctx.width; x++) grayRow[x] = overWhite(grayRow[x], alpha[x * ctx.bytesPerPixel]);
}

// Enlarges a picture with bilinear sampling, one source row at a time.
struct SmoothUpscale {
  std::unique_ptr<uint8_t[]> rows;
  uint8_t* previous = nullptr;
  uint8_t* current = nullptr;
  uint8_t* blended = nullptr;

  bool init(const int outWidth) {
    rows = makeUniqueNoThrow<uint8_t[]>(static_cast<size_t>(outWidth) * 3);
    previous = rows.get();
    if (!previous) return false;
    current = previous + outWidth;
    blended = current + outWidth;
    return true;
  }
  // Source position of output pixel i in 16.16, pixel centers aligned.
  static uint32_t position(const int i, const uint32_t scale_fp, const uint32_t offset_fp) {
    const uint64_t center = offset_fp + (static_cast<uint64_t>(2 * i + 1) * scale_fp) / 2;
    return center > 32768 ? static_cast<uint32_t>(center - 32768) : 0;
  }
  static uint8_t mix(const uint8_t a, const uint8_t b, const uint32_t fraction_fp) {
    return static_cast<uint8_t>((a * (65536 - fraction_fp) + b * fraction_fp) >> 16);
  }
  void addRow(const uint8_t* gray, const int width, const OutputGeometry& geometry) {
    std::swap(previous, current);
    for (int x = 0; x < geometry.outWidth; x++) {
      const uint32_t at = position(x, geometry.scaleX_fp, geometry.srcXOffset_fp);
      const int x0 = std::min(static_cast<int>(at >> 16), width - 1);
      current[x] = mix(gray[x0], gray[std::min(x0 + 1, width - 1)], at & 0xFFFF);
    }
  }
  // Output row outY from the two rows held, or null while it needs a source row below `y`.
  const uint8_t* row(const int outY, const int y, const int height, const OutputGeometry& geometry) {
    const uint32_t at = position(outY, geometry.scaleY_fp, geometry.srcYOffset_fp);
    const int y0 = std::min(static_cast<int>(at >> 16), height - 1);
    const int y1 = std::min(y0 + 1, height - 1);
    if (y1 > y) return nullptr;
    if (y0 == y) return current;
    for (int x = 0; x < geometry.outWidth; x++) blended[x] = mix(previous[x], current[x], at & 0xFFFF);
    return blended;
  }
};

bool PngToBmpConverter::pngFileToBmpStreamInternal(FsFile& pngFile, Print& bmpOut, int targetWidth, int targetHeight,
                                                   bool cover, bool crop, bool adaptiveContain,
                                                   ImageToneProfile toneProfile) {
  // Only covers choose between crop and contain; without `cover`, the flag asks for a sleep picture.
  const bool picture = adaptiveContain && !cover;
  if (picture) adaptiveContain = false;
  gPngToBmpConverterBadImage = false;
  gPngToBmpConverterCardFailed = false;
  // Verify PNG signature
  uint8_t sig[8];
  if (readCard(pngFile, sig, 8) != 8 || memcmp(sig, PNG_SIGNATURE, 8) != 0) {
    LOG_ERR("PNG", "Invalid PNG signature");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // Read IHDR chunk
  uint32_t ihdrLen;
  if (!readBE32(pngFile, ihdrLen)) {
    LOG_ERR("PNG", "Truncated PNG header");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  uint8_t ihdrType[4];
  if (readCard(pngFile, ihdrType, 4) != 4 || memcmp(ihdrType, "IHDR", 4) != 0) {
    LOG_ERR("PNG", "Missing IHDR chunk");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  uint32_t width, height;
  if (!readBE32(pngFile, width) || !readBE32(pngFile, height)) {
    LOG_ERR("PNG", "Truncated PNG header");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  uint8_t ihdrRest[5];
  if (readCard(pngFile, ihdrRest, 5) != 5) {
    LOG_ERR("PNG", "Truncated PNG header");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  uint8_t bitDepth = ihdrRest[0];
  uint8_t colorType = ihdrRest[1];
  uint8_t compression = ihdrRest[2];
  uint8_t filter = ihdrRest[3];
  uint8_t interlace = ihdrRest[4];

  // Skip IHDR CRC
  pngFile.seekCur(4);

  if (compression != 0 || filter != 0) {
    LOG_ERR("PNG", "Unsupported compression/filter method");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  if (interlace != 0) {
    LOG_ERR("PNG", "Interlaced PNGs not supported");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // Safety limits
  const uint32_t maxWidth = picture ? MAX_PICTURE_SIDE : 2048;
  const uint32_t maxHeight = picture ? MAX_PICTURE_SIDE : 3072;

  if (width > maxWidth || height > maxHeight || width == 0 || height == 0) {
    LOG_ERR("PNG", "Image too large or zero (%ux%u)", width, height);
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // The row size and the pixel unpacking below only hold for the depths PNG defines.
  if (!isValidBitDepth(colorType, bitDepth)) {
    LOG_ERR("PNG", "Unsupported bit depth %u for color type %u", bitDepth, colorType);
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // Calculate bytes per pixel and raw row bytes
  uint8_t bytesPerPixel;
  uint32_t rawRowBytes;

  switch (colorType) {
    case PNG_COLOR_GRAYSCALE:
      if (bitDepth == 16) {
        bytesPerPixel = 2;
        rawRowBytes = width * 2;
      } else if (bitDepth == 8) {
        bytesPerPixel = 1;
        rawRowBytes = width;
      } else {
        // Sub-byte: 1, 2, or 4 bits
        bytesPerPixel = 1;
        rawRowBytes = (width * bitDepth + 7) / 8;
      }
      break;
    case PNG_COLOR_RGB:
      bytesPerPixel = (bitDepth == 16) ? 6 : 3;
      rawRowBytes = width * bytesPerPixel;
      break;
    case PNG_COLOR_PALETTE:
      bytesPerPixel = 1;
      rawRowBytes = (width * bitDepth + 7) / 8;
      break;
    case PNG_COLOR_GRAYSCALE_ALPHA:
      bytesPerPixel = (bitDepth == 16) ? 4 : 2;
      rawRowBytes = width * bytesPerPixel;
      break;
    case PNG_COLOR_RGBA:
      bytesPerPixel = (bitDepth == 16) ? 8 : 4;
      rawRowBytes = width * bytesPerPixel;
      break;
    default:
      LOG_ERR("PNG", "Unsupported color type: %d", colorType);
      gPngToBmpConverterBadImage = true;
      return false;
  }

  // Validate raw row bytes won't cause memory issues
  if (rawRowBytes > 16384) {
    LOG_ERR("PNG", "Row too large: %u bytes", rawRowBytes);
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // Initialize decode context
  PngDecodeContext ctx = {};
  ctx.file = &pngFile;
  ctx.width = width;
  ctx.height = height;
  ctx.bitDepth = bitDepth;
  ctx.colorType = colorType;
  ctx.bytesPerPixel = bytesPerPixel;
  ctx.rawRowBytes = rawRowBytes;
  ctx.paletteSize = 0;

  // These rows have the same lifetime, so one allocation avoids leaving small
  // gaps in the constrained internal heap during image conversion.
  const size_t scanlineRowBytes = rawRowBytes;
  auto scanlineRows = makeUniqueNoThrow<uint8_t[]>(scanlineRowBytes * 2);
  if (!scanlineRows) {
    LOG_ERR("PNG", "OOM: scanline buffers (%u bytes each)", rawRowBytes);
    return false;
  }
  ctx.currentRow = scanlineRows.get();
  ctx.previousRow = ctx.currentRow + scanlineRowBytes;

  // Scan for PLTE chunk (palette) and first IDAT chunk
  // We need to read chunks until we find IDAT, collecting PLTE along the way
  bool foundIdat = false;
  while (!foundIdat) {
    uint32_t chunkLen;
    if (!readBE32(pngFile, chunkLen)) break;

    uint8_t chunkType[4];
    if (readCard(pngFile, chunkType, 4) != 4) break;

    if (memcmp(chunkType, "PLTE", 4) == 0) {
      int entries = chunkLen / 3;
      if (entries > 256) entries = 256;
      ctx.paletteSize = entries;
      size_t palBytes = entries * 3;
      if (readCard(pngFile, ctx.palette, palBytes) != static_cast<int>(palBytes)) break;
      // Skip any remaining palette data
      if (chunkLen > palBytes) pngFile.seekCur(chunkLen - palBytes);
      pngFile.seekCur(4);  // CRC
    } else if (colorType == PNG_COLOR_PALETTE && memcmp(chunkType, "tRNS", 4) == 0) {
      uint8_t alpha[256];
      const size_t count = std::min<size_t>(chunkLen, ctx.paletteSize);
      if (readCard(pngFile, alpha, count) != static_cast<int>(count)) break;
      for (size_t i = 0; i < count * 3; i++) ctx.palette[i] = overWhite(ctx.palette[i], alpha[i / 3]);
      pngFile.seekCur(chunkLen - count + 4);  // the rest and the CRC
    } else if (chunkLen == (colorType == PNG_COLOR_RGB ? 6 : 2) &&
               (colorType == PNG_COLOR_RGB || colorType == PNG_COLOR_GRAYSCALE) && memcmp(chunkType, "tRNS", 4) == 0) {
      uint8_t color[6];
      if (readCard(pngFile, color, chunkLen) != static_cast<int>(chunkLen)) break;
      setTransparentColor(ctx, color);
      pngFile.seekCur(4);  // CRC
    } else if (memcmp(chunkType, "IDAT", 4) == 0) {
      ctx.chunkBytesRemaining = chunkLen;
      foundIdat = true;
    } else if (memcmp(chunkType, "IEND", 4) == 0) {
      break;
    } else {
      // Skip unknown chunk
      pngFile.seekCur(chunkLen + 4);
    }
  }

  if (!foundIdat) {
    LOG_ERR("PNG", "No IDAT chunk found");
    gPngToBmpConverterBadImage = true;
    return false;
  }

  // Initialize streaming decompressor with 32KB window for back-reference history
  if (!ctx.reader.init(true)) {
    LOG_ERR("PNG", "Failed to init inflate stream");
    return false;
  }
  ctx.reader.setFill(pngIdatFillCallback, &ctx);
  // PNG IDAT data is zlib-wrapped (2-byte header + trailing adler32)
  ctx.reader.setZlibWrapped();

  if (picture && !crop) {
    fitBoxToSource(static_cast<int>(width), static_cast<int>(height), targetWidth, targetHeight);
    crop = true;  // the box has the picture's shape now
  }

  // Calculate output dimensions. Crop mode behaves like CSS object-fit: cover:
  // scale to fill the requested box, then sample a centered source crop before dithering.
  const bool containInsteadOfCrop =
      crop && adaptiveContain &&
      shouldContainAdaptive(static_cast<int>(width), static_cast<int>(height), targetWidth, targetHeight);
  const bool cropOutput = crop && !containInsteadOfCrop;
  const OutputGeometry geometry =
      calculateOutputGeometry(static_cast<int>(width), static_cast<int>(height), targetWidth, targetHeight, cropOutput);
  const int outWidth = geometry.outWidth;
  const int outHeight = geometry.outHeight;
  const bool needsScaling = geometry.needsScaling;

  // Write BMP header
  int bytesPerRow;
  if (USE_8BIT_OUTPUT && !cover) {
    writeBmpHeader8bit(bmpOut, outWidth, outHeight);
    bytesPerRow = (outWidth + 3) / 4 * 4;
  } else if (cover) {
    writeCoverBmpHeader(bmpOut, outWidth, outHeight);
    bytesPerRow = coverRowBytes(outWidth);
  } else {
    writeBmpHeader2bit(bmpOut, outWidth, outHeight);
    bytesPerRow = (outWidth * 2 + 31) / 32 * 4;
  }

  // The encoded and grayscale rows are also used together for the whole
  // conversion, so keep them in one automatically owned scratch allocation.
  const size_t rowScratchBytes = static_cast<size_t>(bytesPerRow) + static_cast<size_t>(width);
  auto rowScratch = makeUniqueNoThrow<uint8_t[]>(rowScratchBytes);
  if (!rowScratch) {
    LOG_ERR("PNG", "OOM: row scratch buffer (%u bytes)", static_cast<unsigned>(rowScratchBytes));
    return false;
  }
  uint8_t* rowBuffer = rowScratch.get();
  uint8_t* grayRow = rowBuffer + bytesPerRow;

  // Create ditherers (same as JpegToBmpConverter)
  std::unique_ptr<AtkinsonDitherer> atkinsonDitherer;
  std::unique_ptr<FloydSteinbergDitherer> fsDitherer;
  std::unique_ptr<CoverDitherer> coverDitherer;

  if (cover) {
    coverDitherer = makeUniqueNoThrow<CoverDitherer>(outWidth);
    if (!coverDitherer || !coverDitherer->isValid()) {
      LOG_ERR("PNG", "OOM: CoverDitherer or row buffers");
      return false;
    }
  } else if (!USE_8BIT_OUTPUT) {
    if (USE_ATKINSON) {
      atkinsonDitherer = makeUniqueNoThrow<AtkinsonDitherer>(outWidth, toneProfile);
      if (!atkinsonDitherer || !atkinsonDitherer->isValid()) {
        LOG_ERR("PNG", "OOM: AtkinsonDitherer or row buffers");
        return false;
      }
    } else if (USE_FLOYD_STEINBERG) {
      fsDitherer = makeUniqueNoThrow<FloydSteinbergDitherer>(outWidth, toneProfile);
      if (!fsDitherer || !fsDitherer->isValid()) {
        LOG_ERR("PNG", "OOM: FloydSteinbergDitherer or row buffers");
        return false;
      }
    }
  }

  // Scaling accumulators
  std::unique_ptr<uint32_t[]> rowAccum;
  std::unique_ptr<uint32_t[]> rowCount;
  int currentOutY = 0;
  uint32_t nextOutY_srcStart = 0;

  SmoothUpscale smooth;
  const bool smoothUpscale = picture && needsScaling && geometry.scaleX_fp <= 65536 && geometry.scaleY_fp <= 65536;
  if (smoothUpscale) {
    if (!smooth.init(outWidth)) {
      LOG_ERR("PNG", "OOM: smoothing rows");
      return false;
    }
  } else if (needsScaling) {
    rowAccum = makeUniqueNoThrow<uint32_t[]>(outWidth);
    rowCount = makeUniqueNoThrow<uint32_t[]>(outWidth);
    if (!rowAccum || !rowCount) {
      LOG_ERR("PNG", "OOM: scaling accumulators");
      return false;
    }
    nextOutY_srcStart = geometry.srcYOffset_fp + geometry.scaleY_fp;
  }

  bool success = true;
  uint8_t rowsSinceYield = 0;

  // Process each scanline
  for (uint32_t y = 0; success && y < height; y++) {
    // Decode one scanline
    if (!decodeScanline(ctx)) {
      LOG_ERR("PNG", "Failed to decode scanline %u", y);
      // Damaged or truncated image data.
      gPngToBmpConverterBadImage = true;
      success = false;
      break;
    }

    // Batch-convert entire scanline to grayscale (one branch, tight loop)
    convertScanlineToGray(ctx, grayRow);
    blendRowOverWhite(ctx, grayRow);
    // A large picture has many rows above its crop, and several for each row written.
    if (picture) yieldDuringDecode(rowsSinceYield);
    // The next row's filter reads this one, even when it is above the crop and not drawn.
    std::swap(ctx.previousRow, ctx.currentRow);

    if (smoothUpscale) {
      smooth.addRow(grayRow, static_cast<int>(width), geometry);
      while (currentOutY < outHeight) {
        const uint8_t* row = smooth.row(currentOutY, static_cast<int>(y), static_cast<int>(height), geometry);
        if (!row) break;
        memset(rowBuffer, 0, bytesPerRow);
        for (int x = 0; x < outWidth; x++) {
          rowBuffer[x / 4] |= atkinsonDitherer->processPixel(adjustPixel(row[x]), x) << (6 - (x % 4) * 2);
        }
        atkinsonDitherer->nextRow();
        if (bmpOut.write(rowBuffer, bytesPerRow) != static_cast<size_t>(bytesPerRow)) {
          success = false;
          break;
        }
        currentOutY++;
      }
    } else if (!needsScaling) {
      // Direct output (no scaling)
      memset(rowBuffer, 0, bytesPerRow);

      if (USE_8BIT_OUTPUT && !cover) {
        for (int x = 0; x < outWidth; x++) {
          rowBuffer[x] = adjustPixel(grayRow[x]);
        }
      } else if (cover) {
        for (int x = 0; x < outWidth; x++) {
          putCoverPixel(rowBuffer, x, coverDitherer->processPixel(grayRow[x], x));
        }
        coverDitherer->nextRow();
      } else {
        for (int x = 0; x < outWidth; x++) {
          const uint8_t gray = adjustPixel(grayRow[x]);
          uint8_t twoBit;
          if (atkinsonDitherer) {
            twoBit = atkinsonDitherer->processPixel(gray, x);
          } else if (fsDitherer) {
            twoBit = fsDitherer->processPixel(gray, x);
          } else {
            twoBit = quantize(gray, x, y);
          }
          const int byteIndex = (x * 2) / 8;
          const int bitOffset = 6 - ((x * 2) % 8);
          rowBuffer[byteIndex] |= (twoBit << bitOffset);
        }
        if (atkinsonDitherer)
          atkinsonDitherer->nextRow();
        else if (fsDitherer)
          fsDitherer->nextRow();
      }
      if (bmpOut.write(rowBuffer, bytesPerRow) != static_cast<size_t>(bytesPerRow)) {
        success = false;
        break;
      }
      yieldDuringDecode(rowsSinceYield);
    } else {
      const uint64_t srcY_fp = static_cast<uint64_t>(y + 1) << 16;
      if (srcY_fp <= geometry.srcYOffset_fp) {
        continue;
      }

      // Area-averaging scaling (same as JpegToBmpConverter)
      for (int outX = 0; outX < outWidth; outX++) {
        const uint64_t srcXStart_fp =
            static_cast<uint64_t>(geometry.srcXOffset_fp) + static_cast<uint64_t>(outX) * geometry.scaleX_fp;
        const uint64_t srcXEnd_fp =
            static_cast<uint64_t>(geometry.srcXOffset_fp) + static_cast<uint64_t>(outX + 1) * geometry.scaleX_fp;
        const int srcXStart = std::min(static_cast<int>(width) - 1, static_cast<int>(srcXStart_fp >> 16));
        const int srcXEnd = std::min(static_cast<int>(width), static_cast<int>(srcXEnd_fp >> 16));

        int sum = 0;
        int count = 0;
        for (int srcX = srcXStart; srcX < srcXEnd && srcX < static_cast<int>(width); srcX++) {
          sum += grayRow[srcX];
          count++;
        }

        if (count == 0 && srcXStart < static_cast<int>(width)) {
          sum = grayRow[srcXStart];
          count = 1;
        }

        rowAccum[outX] += sum;
        rowCount[outX] += count;
      }

      // Check if we've crossed into the next output row(s)
      // Output all rows whose boundaries we've crossed (handles both up and downscaling)
      // For upscaling, one source row may produce multiple output rows
      while (srcY_fp >= nextOutY_srcStart && currentOutY < outHeight) {
        memset(rowBuffer, 0, bytesPerRow);

        if (USE_8BIT_OUTPUT && !cover) {
          for (int x = 0; x < outWidth; x++) {
            const uint8_t gray = (rowCount[x] > 0) ? (rowAccum[x] / rowCount[x]) : 0;
            rowBuffer[x] = adjustPixel(gray);
          }
        } else if (cover) {
          for (int x = 0; x < outWidth; x++) {
            const uint8_t gray = (rowCount[x] > 0) ? (rowAccum[x] / rowCount[x]) : 0;
            putCoverPixel(rowBuffer, x, coverDitherer->processPixel(gray, x));
          }
          coverDitherer->nextRow();
        } else {
          for (int x = 0; x < outWidth; x++) {
            const uint8_t gray = adjustPixel((rowCount[x] > 0) ? (rowAccum[x] / rowCount[x]) : 0);
            uint8_t twoBit;
            if (atkinsonDitherer) {
              twoBit = atkinsonDitherer->processPixel(gray, x);
            } else if (fsDitherer) {
              twoBit = fsDitherer->processPixel(gray, x);
            } else {
              twoBit = quantize(gray, x, currentOutY);
            }
            const int byteIndex = (x * 2) / 8;
            const int bitOffset = 6 - ((x * 2) % 8);
            rowBuffer[byteIndex] |= (twoBit << bitOffset);
          }
          if (atkinsonDitherer)
            atkinsonDitherer->nextRow();
          else if (fsDitherer)
            fsDitherer->nextRow();
        }

        if (bmpOut.write(rowBuffer, bytesPerRow) != static_cast<size_t>(bytesPerRow)) {
          success = false;
          break;
        }
        currentOutY++;
        yieldDuringDecode(rowsSinceYield);

        nextOutY_srcStart = static_cast<uint32_t>(static_cast<uint64_t>(geometry.srcYOffset_fp) +
                                                  static_cast<uint64_t>(currentOutY + 1) * geometry.scaleY_fp);

        // For upscaling: don't reset accumulators if next output row uses same source data
        // Only reset when we'll move to a new source row
        if (srcY_fp >= nextOutY_srcStart) {
          // More output rows to emit from same source - keep accumulator data
          continue;
        }
        // Moving to next source row - reset accumulators
        memset(rowAccum.get(), 0, outWidth * sizeof(uint32_t));
        memset(rowCount.get(), 0, outWidth * sizeof(uint32_t));
      }
    }
  }

  return success;
}

bool PngToBmpConverter::pngFileToBmpStream(FsFile& pngFile, Print& bmpOut, bool crop, ImageToneProfile toneProfile) {
  // Use runtime display dimensions (swapped for portrait cover sizing)
  const int targetWidth = display.getDisplayHeight();
  const int targetHeight = display.getDisplayWidth();
  return pngFileToBmpStreamInternal(pngFile, bmpOut, targetWidth, targetHeight, false, crop, false, toneProfile);
}

bool PngToBmpConverter::pngFileToPictureBmp(FsFile& pngFile, Print& bmpOut, const int width, const int height,
                                            const bool crop, const ImageToneProfile toneProfile) {
  return pngFileToBmpStreamInternal(pngFile, bmpOut, width, height, false, crop, true, toneProfile);
}

bool PngToBmpConverter::pngFileToCoverBmp(FsFile& pngFile, Print& bmpOut, int targetMaxWidth, int targetMaxHeight,
                                          bool adaptiveContain) {
  return pngFileToBmpStreamInternal(pngFile, bmpOut, targetMaxWidth, targetMaxHeight, true, true, adaptiveContain);
}

bool PngToBmpConverter::lastFailureWasBadImage() { return gPngToBmpConverterBadImage && !gPngToBmpConverterCardFailed; }
