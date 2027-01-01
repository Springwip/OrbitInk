#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#include "../Memory/Memory.h"
#include "ImageToneProfile.h"

struct BmpHeader;

// Helper functions
uint8_t quantize(int gray, int x, int y);
uint8_t quantizeSimple(int gray);
int adjustPixel(int gray);

struct GrayPlanePixel {
  bool write;
  bool black;
};

// Levels: black, dark, light, white. drawPixel(true) clears a framebuffer bit.
constexpr GrayPlanePixel grayPlanePixel(uint8_t level, bool msb, bool absolute) {
  if (absolute) return {true, !(level == 3 || level == (msb ? 2 : 1))};
  return {msb ? (level == 1 || level == 2) : level == 1, false};
}

// Shrinks a width x height box to the largest one of the source's shape (Fit), rounded as
// BmpToBmpConverter does.
inline void fitBoxToSource(const int srcWidth, const int srcHeight, int& width, int& height) {
  if (static_cast<int64_t>(srcWidth) * height > static_cast<int64_t>(srcHeight) * width) {
    height = static_cast<int>(static_cast<int64_t>(srcHeight) * width / srcWidth);
    if (height < 1) height = 1;
  } else {
    width = static_cast<int>(static_cast<int64_t>(srcWidth) * height / srcHeight);
    if (width < 1) width = 1;
  }
}

enum class BmpRowOrder { BottomUp, TopDown };

// Populates a 1-bit BMP header in the provided memory.
void createBmpHeader(BmpHeader* bmpHeader, int width, int height, BmpRowOrder rowOrder);

// 1-bit error diffusion for covers and thumbnails (Floyd-Steinberg weights, the whole
// error passed on). Atkinson, used before 2.1.0-beta.4, kept only 6/8 of each pixel's
// error: mid-tones and soft gradients (a face, a cloth cover) turned into scattered
// dots or flat black and white, the "grainy" small covers of field report 19/12.
// Passing the whole error keeps each area's average gray (measured on the cover corpus
// of docs/file-formats.md "Cover thumbnails revision 3": the blurred tone error drops
// from about 15 to about 6 gray levels at Home's sizes). Same idea as CrossInk eae52ea4
// ("preserve detail in Cover Grid thumbnails"), applied to every 1-bit cover here.
//     X   7/16
// 3/16 5/16 1/16
template <int Levels>
class ErrorDiffusionDitherer {
 public:
  explicit ErrorDiffusionDitherer(int width) {
    if (width <= 0) return;
    const size_t candidateRowSize = static_cast<size_t>(width) + 2;
    if (candidateRowSize > SIZE_MAX / (2 * sizeof(int16_t))) return;
    rowSize = candidateRowSize;
    errorRows = makeUniqueNoThrow<int16_t[]>(rowSize * 2);
    if (!errorRows) return;
    reset();
    errorRow0 = errorRows.get();
    errorRow1 = errorRow0 + rowSize;
  }

  bool isValid() const { return errorRows != nullptr; }

  ErrorDiffusionDitherer(const ErrorDiffusionDitherer& other) = delete;
  ErrorDiffusionDitherer& operator=(const ErrorDiffusionDitherer& other) = delete;

  // Pixels must come left to right, one row at a time (x = 0 .. width - 1, then
  // nextRow()). Returns 0 for black, Levels - 1 for white.
  uint8_t processPixel(int gray, int x) {
    if (!isValid()) return nearest(adjustPixel(gray));

    gray = adjustPixel(gray);
    // Index x + 1: one guard cell on each side keeps the neighbours in bounds.
    int adjusted = gray + errorRow0[x + 1];
    if (adjusted < 0) adjusted = 0;
    if (adjusted > 255) adjusted = 255;

    const uint8_t quantized = nearest(adjusted);
    const int error = adjusted - quantized * 255 / (Levels - 1);
    // Integer split that loses nothing: the remainder goes to the pixel below.
    const int right = error * 7 / 16;
    const int downLeft = error * 3 / 16;
    const int downRight = error / 16;
    errorRow0[x + 2] += right;
    errorRow1[x] += downLeft;
    errorRow1[x + 1] += error - right - downLeft - downRight;
    errorRow1[x + 2] += downRight;
    return quantized;
  }

  void nextRow() {
    if (!isValid()) return;
    int16_t* temp = errorRow0;
    errorRow0 = errorRow1;
    errorRow1 = temp;
    memset(errorRow1, 0, rowSize * sizeof(int16_t));
  }

  void reset() {
    if (!errorRows) return;
    memset(errorRows.get(), 0, rowSize * 2 * sizeof(int16_t));
  }

 private:
  static uint8_t nearest(int gray) { return static_cast<uint8_t>((gray * (Levels - 1) + 127) / 255); }

  size_t rowSize{0};
  std::unique_ptr<int16_t[]> errorRows;
  int16_t* errorRow0 = nullptr;
  int16_t* errorRow1 = nullptr;
};
using Mono1BitDitherer = ErrorDiffusionDitherer<2>;

// Bits per pixel of the cover thumbnails (Home, Library, catalogue): black and white dots,
// or 16 greys on a panel that shows them.
#ifndef ORBITINK_COVER_BITS
#if ORBITINK_UI_DENSITY_HIGH && (!defined(ORBITINK_METALIO_GRAYSCALE) || ORBITINK_METALIO_GRAYSCALE)
#define ORBITINK_COVER_BITS 4
#else
#define ORBITINK_COVER_BITS 1
#endif
#endif
inline constexpr int kCoverBits = ORBITINK_COVER_BITS;
static_assert(kCoverBits == 1 || kCoverBits == 4);
using CoverDitherer = ErrorDiffusionDitherer<(1 << kCoverBits)>;
constexpr int coverRowBytes(const int width) { return (width * kCoverBits + 31) / 32 * 4; }
// Sets pixel x of a cover row cleared to 0: BMP order, the leftmost pixel in the high bits.
inline void putCoverPixel(uint8_t* row, const int x, const uint8_t level) {
  const int bit = x * kCoverBits;
  row[bit / 8] |= static_cast<uint8_t>(level << (8 - kCoverBits - bit % 8));
}

// Decision boundaries and error-diffusion reference values for a four-tone image.
struct ImageTonePalette {
  uint8_t thresholds[3];
  uint8_t levels[4];

  uint8_t quantize(int gray) const {
    if (gray < thresholds[0]) return 0;
    if (gray < thresholds[1]) return 1;
    if (gray < thresholds[2]) return 2;
    return 3;
  }
};

inline constexpr ImageTonePalette legacyTonePalette{{30, 50, 140}, {15, 30, 80, 210}};
inline constexpr ImageTonePalette evenTonePalette{{43, 128, 213}, {0, 85, 170, 255}};

// The panel's four image gray levels as its display driver measured them (black, dark, light,
// white; 0 = black, 255 = white), which Even images dither to, split at the midpoints (after
// CrossPoint 326ab3e). Even spacing until setPanelGrayLevels() runs at display start, which
// also sets the cache-name tag (ImageToneProfile.h).
inline ImageTonePalette g_panelTonePalette = evenTonePalette;
inline void setPanelGrayLevels(const uint8_t levels[4]) {
  ImageTonePalette palette{};
  for (int i = 0; i < 4; ++i) palette.levels[i] = levels[i];
  for (int i = 0; i < 3; ++i) palette.thresholds[i] = static_cast<uint8_t>((levels[i] + levels[i + 1] + 1) / 2);
  g_panelTonePalette = palette;
  if (memcmp(levels, evenTonePalette.levels, sizeof(evenTonePalette.levels)) == 0) {
    g_panelGrayLevelsTag[0] = '\0';
  } else {
    snprintf(g_panelGrayLevelsTag, sizeof(g_panelGrayLevelsTag), "_lv%02x%02x%02x%02x", levels[0], levels[1], levels[2],
             levels[3]);
  }
}
inline const ImageTonePalette& paletteFor(ImageToneProfile profile) {
  switch (profile) {
    case ImageToneProfile::Legacy:
      return legacyTonePalette;
    case ImageToneProfile::Even:
      return g_panelTonePalette;
  }
  return legacyTonePalette;
}

// Atkinson dithering - distributes only 6/8 (75%) of error for cleaner results
// Error distribution pattern:
//     X  1/8 1/8
// 1/8 1/8 1/8
//     1/8
// Less error buildup = fewer artifacts than Floyd-Steinberg
class AtkinsonDitherer {
 public:
  explicit AtkinsonDitherer(int width, ImageToneProfile toneProfile = ImageToneProfile::Legacy)
      : palette(paletteFor(toneProfile)) {
    if (width <= 0) return;
    const size_t candidateRowSize = static_cast<size_t>(width) + 4;
    if (candidateRowSize > SIZE_MAX / (3 * sizeof(int16_t))) return;
    rowSize = candidateRowSize;
    errorRows = makeUniqueNoThrow<int16_t[]>(rowSize * 3);
    if (!errorRows) return;
    errorRow0 = errorRows.get();
    errorRow1 = errorRow0 + rowSize;
    errorRow2 = errorRow1 + rowSize;
  }
  // **1. EXPLICITLY DELETE THE COPY CONSTRUCTOR**
  AtkinsonDitherer(const AtkinsonDitherer& other) = delete;

  // **2. EXPLICITLY DELETE THE COPY ASSIGNMENT OPERATOR**
  AtkinsonDitherer& operator=(const AtkinsonDitherer& other) = delete;

  bool isValid() const { return errorRows != nullptr; }

  uint8_t processPixel(int gray, int x) {
    // Add accumulated error
    int adjusted = gray + (isValid() ? errorRow0[x + 2] : 0);
    if (adjusted < 0) adjusted = 0;
    if (adjusted > 255) adjusted = 255;

    const uint8_t quantized = palette.quantize(adjusted);
    if (!isValid()) return quantized;
    const int quantizedValue = palette.levels[quantized];

    // Calculate error (only distribute 6/8 = 75%)
    int error = (adjusted - quantizedValue) >> 3;  // error/8

    // Distribute 1/8 to each of 6 neighbors
    errorRow0[x + 3] += error;  // Right
    errorRow0[x + 4] += error;  // Right+1
    errorRow1[x + 1] += error;  // Bottom-left
    errorRow1[x + 2] += error;  // Bottom
    errorRow1[x + 3] += error;  // Bottom-right
    errorRow2[x + 2] += error;  // Two rows down

    return quantized;
  }

  void nextRow() {
    if (!isValid()) return;
    int16_t* temp = errorRow0;
    errorRow0 = errorRow1;
    errorRow1 = errorRow2;
    errorRow2 = temp;
    memset(errorRow2, 0, rowSize * sizeof(int16_t));
  }

  void reset() {
    if (!isValid()) return;
    memset(errorRow0, 0, rowSize * sizeof(int16_t));
    memset(errorRow1, 0, rowSize * sizeof(int16_t));
    memset(errorRow2, 0, rowSize * sizeof(int16_t));
  }

 private:
  const ImageTonePalette& palette;
  size_t rowSize{0};
  std::unique_ptr<int16_t[]> errorRows;
  int16_t* errorRow0 = nullptr;
  int16_t* errorRow1 = nullptr;
  int16_t* errorRow2 = nullptr;
};

// Floyd-Steinberg error diffusion dithering with serpentine scanning
// Serpentine scanning alternates direction each row to reduce "worm" artifacts
// Error distribution pattern (left-to-right):
//       X   7/16
// 3/16 5/16 1/16
// Error distribution pattern (right-to-left, mirrored):
// 1/16 5/16 3/16
//      7/16  X
class FloydSteinbergDitherer {
 public:
  explicit FloydSteinbergDitherer(int width, ImageToneProfile toneProfile = ImageToneProfile::Legacy)
      : palette(paletteFor(toneProfile)), rowCount(0) {
    if (width <= 0) return;
    const size_t candidateRowSize = static_cast<size_t>(width) + 2;
    if (candidateRowSize > SIZE_MAX / (2 * sizeof(int16_t))) return;
    rowSize = candidateRowSize;
    errorRows = makeUniqueNoThrow<int16_t[]>(rowSize * 2);
    if (!errorRows) return;
    errorCurRow = errorRows.get();
    errorNextRow = errorCurRow + rowSize;
  }

  bool isValid() const { return errorRows != nullptr; }

  // **1. EXPLICITLY DELETE THE COPY CONSTRUCTOR**
  FloydSteinbergDitherer(const FloydSteinbergDitherer& other) = delete;

  // **2. EXPLICITLY DELETE THE COPY ASSIGNMENT OPERATOR**
  FloydSteinbergDitherer& operator=(const FloydSteinbergDitherer& other) = delete;

  // Process a single pixel and return quantized 2-bit value
  // x is the logical x position (0 to width-1), direction handled internally
  uint8_t processPixel(int gray, int x) {
    // Add accumulated error to this pixel
    int adjusted = gray + (isValid() ? errorCurRow[x + 1] : 0);

    // Clamp to valid range
    if (adjusted < 0) adjusted = 0;
    if (adjusted > 255) adjusted = 255;

    const uint8_t quantized = palette.quantize(adjusted);
    if (!isValid()) return quantized;
    const int quantizedValue = palette.levels[quantized];

    // Calculate error
    int error = adjusted - quantizedValue;

    // Distribute error to neighbors (serpentine: direction-aware)
    if (!isReverseRow()) {
      // Left to right: standard distribution
      // Right: 7/16
      errorCurRow[x + 2] += (error * 7) >> 4;
      // Bottom-left: 3/16
      errorNextRow[x] += (error * 3) >> 4;
      // Bottom: 5/16
      errorNextRow[x + 1] += (error * 5) >> 4;
      // Bottom-right: 1/16
      errorNextRow[x + 2] += (error) >> 4;
    } else {
      // Right to left: mirrored distribution
      // Left: 7/16
      errorCurRow[x] += (error * 7) >> 4;
      // Bottom-right: 3/16
      errorNextRow[x + 2] += (error * 3) >> 4;
      // Bottom: 5/16
      errorNextRow[x + 1] += (error * 5) >> 4;
      // Bottom-left: 1/16
      errorNextRow[x] += (error) >> 4;
    }

    return quantized;
  }

  // Call at the end of each row to swap buffers
  void nextRow() {
    if (!isValid()) return;
    // Swap buffers
    int16_t* temp = errorCurRow;
    errorCurRow = errorNextRow;
    errorNextRow = temp;
    // Clear the next row buffer
    memset(errorNextRow, 0, rowSize * sizeof(int16_t));
    rowCount++;
  }

  // Check if current row should be processed in reverse
  bool isReverseRow() const { return (rowCount & 1) != 0; }

  // Reset for a new image or MCU block
  void reset() {
    if (!isValid()) return;
    memset(errorCurRow, 0, rowSize * sizeof(int16_t));
    memset(errorNextRow, 0, rowSize * sizeof(int16_t));
    rowCount = 0;
  }

 private:
  const ImageTonePalette& palette;
  int rowCount;
  size_t rowSize{0};
  std::unique_ptr<int16_t[]> errorRows;
  int16_t* errorCurRow = nullptr;
  int16_t* errorNextRow = nullptr;
};
