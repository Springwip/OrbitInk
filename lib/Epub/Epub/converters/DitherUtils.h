#pragma once

#include <stdint.h>

// 4x4 Bayer matrix for ordered dithering
inline const uint8_t bayer4x4[4][4] = {
    {0, 8, 2, 10},
    {12, 4, 14, 6},
    {3, 11, 1, 9},
    {15, 7, 13, 5},
};

// Final monochrome pixels use the cache's black/white endpoints, not shades.
inline uint8_t quantizeGrayToMono(uint8_t gray, int x, int y, bool dither) {
  const int threshold = dither ? bayer4x4[y & 3][x & 3] * 16 + 8 : 128;
  return gray < threshold ? 0 : 3;
}

// Divide the full 8-bit range into four equally sized display levels.
inline uint8_t quantizeGrayTo4Level(uint8_t gray) { return gray >> 6; }

// Apply Bayer dithering and quantize to 4 levels (0-3)
// Stateless - works correctly with any pixel processing order
inline uint8_t applyBayerDither4Level(uint8_t gray, int x, int y) {
  int bayer = bayer4x4[y & 3][x & 3];
  int dither = (bayer - 8) * 5;  // Scale to +/-40 (half of quantization step 85)

  int adjusted = gray + dither;
  if (adjusted < 0) adjusted = 0;
  if (adjusted > 255) adjusted = 255;

  if (adjusted < 64) return 0;
  if (adjusted < 128) return 1;
  if (adjusted < 192) return 2;
  return 3;
}

// Bayer dithering to the four gray levels the panel really shows (black, dark,
// light, white; 0 = black), as BitmapHelpers' panel palette holds them (EEGO A4:
// 0/87/168/255). Each pixel picks one of the two levels around its gray, the
// lighter one for the share of the 4x4 cells its position in that interval
// asks for, so a region's average on the panel is its source gray. The even
// quantizer above maps to quarters of the range instead, which pushes light
// grays to white and dark grays to black.
// Callers pass levels ordered black..white with gaps above 2 * PAPER_SNAP.
// Grays within PAPER_SNAP of black or white print solid: JPEG paper backgrounds
// (often 245-254) would otherwise carry a regular dot pattern on e-ink.
inline constexpr uint8_t PAPER_SNAP = 8;
inline uint8_t applyBayerDitherToLevels(uint8_t gray, int x, int y, const uint8_t (&levels)[4]) {
  if (gray <= levels[0] + PAPER_SNAP) return 0;
  if (gray + PAPER_SNAP >= levels[3]) return 3;
  uint8_t lower = 0;
  while (lower < 2 && gray >= levels[lower + 1]) ++lower;
  const int span = levels[lower + 1] - levels[lower];
  if (span <= 0) return static_cast<uint8_t>(lower + 1);
  // Lighter level when (gray - low) / span > (bayer + 0.5) / 16.
  const int bayer = bayer4x4[y & 3][x & 3];
  return (gray - levels[lower]) * 32 > (2 * bayer + 1) * span ? static_cast<uint8_t>(lower + 1) : lower;
}
