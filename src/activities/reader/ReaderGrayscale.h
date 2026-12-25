#pragma once

#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>

namespace ReaderUtils {

// Grayscale anti-aliasing pass. Renders content twice (LSB + MSB) to build
// the grayscale buffer. Only the content callback is re-rendered — status bars
// and other overlays should be drawn before calling this.
// Kept as a template to avoid std::function overhead; instantiated once per reader type.
template <typename RenderFn>
void renderAntiAliased(GfxRenderer& renderer, RenderFn&& renderFn) {
  if (!renderer.storeBwBuffer()) {
    LOG_ERR("READER", "Failed to store BW buffer for anti-aliasing");
    // Combined drivers still owe the page its initial B/W presentation.
    renderer.cleanupGrayscaleWithFrameBuffer();
    return;
  }

  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  renderFn();
  renderer.copyGrayscaleLsbBuffers();

  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  renderFn();
  renderer.copyGrayscaleMsbBuffers();

  renderer.displayGrayBuffer();
  renderer.setRenderMode(GfxRenderer::BW);

  renderer.restoreBwBuffer();
}

// The same two passes for a preview inside an interface screen, on a panel that shows 16 levels:
// their greys join the screen's own, before it is sent. False where the pass above is due.
template <typename RenderFn>
bool toneAntiAliased(GfxRenderer& renderer, RenderFn&& renderFn) {
#if ORBITINK_UI_TONES
  const size_t bytes = renderer.getBufferSize();
  const HeapByteBuffer screen = makeHeapByteBufferNoThrow(bytes);
  const HeapByteBuffer lsb = makeHeapByteBufferNoThrow(bytes);
  if (!screen || !lsb) return false;
  uint8_t* frame = renderer.getFrameBuffer();
  memcpy(screen.get(), frame, bytes);
  // Not clearScreen(): the screen's greys stay.
  memset(frame, 0, bytes);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  renderFn();
  memcpy(lsb.get(), frame, bytes);
  memset(frame, 0, bytes);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  renderFn();
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.toneGrays(screen.get(), lsb.get());
  return true;
#else
  (void)renderer;
  (void)renderFn;
  return false;
#endif
}

}  // namespace ReaderUtils
