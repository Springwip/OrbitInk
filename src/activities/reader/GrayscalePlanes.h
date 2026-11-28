#pragma once
#include <GfxRenderer.h>
#include <Logging.h>

#include <cstdint>

namespace ReaderUtils {
// Render both whole AA planes (cleared to 0x00). Text-only content takes one
// traversal through the renderer's gray-pair target; anything the pair cannot
// reproduce exactly (shapes, scaled glyphs, highlights, images) re-renders
// each plane separately, so the planes always match two separate passes.
// renderPlane() draws with the render mode already set and returns false on
// failure. Leaves the renderer in a gray render mode.
template <typename PlaneFn>
bool renderGrayscalePlanes(GfxRenderer& renderer, uint8_t* lsb, uint8_t* msb, PlaneFn&& renderPlane) {
  const int height = renderer.getDisplayHeight();
#if CROSSINK_GFX_GRAY_PAIR
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  renderer.beginGrayPairTarget(lsb, msb, height);
  renderer.clearScreen(0x00);
  const bool ok = renderPlane();
  const bool exact = renderer.endGrayPairTarget();
  if (!ok) return false;
  if (exact) return true;
  LOG_DBG("READER", "Gray pair declined; rendering planes separately");
#endif
  for (const auto mode : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
    renderer.setRenderMode(mode);
    renderer.beginStripTarget(mode == GfxRenderer::GRAYSCALE_LSB ? lsb : msb, 0, height);
    renderer.clearScreen(0x00);
    const bool planeOk = renderPlane();
    renderer.endStripTarget();
    if (!planeOk) return false;
  }
  return true;
}

}  // namespace ReaderUtils
