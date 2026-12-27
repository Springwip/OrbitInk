#pragma once

#include <cstdint>

// PNG gray and palette rows of 1, 2 or 4 bits hold several samples per byte, the first one in
// the high bits. PNGdec hands these rows over as they are in the file.
inline uint8_t readPackedSample(const uint8_t* pixels, const int x, const int bitsPerSample) {
  if (bitsPerSample == 8) return pixels[x];

  const int bitOffset = x * bitsPerSample;
  const int shift = 8 - bitsPerSample - (bitOffset & 7);
  const uint8_t mask = (1U << bitsPerSample) - 1;
  return (pixels[bitOffset >> 3] >> shift) & mask;
}

// A gray sample stretched to 0-255. Palette indexes are not to be stretched.
inline uint8_t expandSampleToByte(const uint8_t sample, const int bitsPerSample) {
  if (bitsPerSample == 8) return sample;
  const uint8_t maxSample = (1U << bitsPerSample) - 1;
  return static_cast<uint8_t>((sample * 255U) / maxSample);
}
