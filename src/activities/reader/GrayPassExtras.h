#pragma once
#include <cstdint>

namespace ReaderUtils {
// Optional inputs and outputs of a reader gray pass (DeferredGrayscale.h and
// EpubGrayscale::runTiledGrayscalePass).
struct GrayPassExtras {
  // Complete planes (display width bytes x display height) already drawn for this
  // page exactly as the pass would draw them; sent instead of drawing.
  const uint8_t* lsb = nullptr;
  const uint8_t* msb = nullptr;
  bool planesHoldImages = false;  // else text only: a pass with images draws its own
  // Runs while the gray waveform drives the panel (GfxRenderer::displayGrayBuffer()).
  void (*idleWork)(void* ctx) = nullptr;
  void* idleContext = nullptr;
  bool usedPlanes = false;
  bool idleWorkRan = false;
};
}  // namespace ReaderUtils
