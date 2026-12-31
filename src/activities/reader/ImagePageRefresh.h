#pragma once

#include <HalDisplay.h>

// The B/W refreshes that bring a page with images to the panel, before its gray pass.
// Kept apart from the reader so test/a4_image_page_refresh can run the same decisions
// against the SDK's real A4 driver.
namespace ImagePageRefresh {

struct Request {
  bool gray = false;               // a gray pass follows (images or text)
  bool cleanPending = false;       // a full clean was asked for: first image after other UI, manual refresh
  bool directBase = false;         // the panel goes straight to the image base (UC8179)
  bool combinedBase = false;       // the base waits for the gray planes: both in one refresh (EPDiy)
  bool cleanCoversImages = false;  // a clean refresh flashes every pixel (EEGO A4)
  HalDisplay::RefreshMode cleanMode = HalDisplay::HALF_REFRESH;
  // Optional: draws the page's gray planes while the clean refresh runs. It may not run.
  void (*grayWork)(void* ctx) = nullptr;
  void* grayContext = nullptr;
};

// blank() whites out the image area of the composed page, compose() draws it back and
// overlay() adds what must stay on top of the images.
template <typename Renderer, typename Blank, typename Compose, typename Overlay>
void showBase(Renderer& renderer, const Request& request, Blank&& blank, Compose&& compose, Overlay&& overlay) {
  // The panel draws the finished page once, every pixel driven through black: neither a white
  // area first nor a base of its own would show anything more.
  if (request.combinedBase && (request.gray || request.cleanPending)) {
    overlay();
    if (request.gray) {
      renderer.displayGrayscaleBase(request.cleanMode);
    } else {
      renderer.displayBuffer(request.cleanMode);
    }
    return;
  }
  // One clean refresh of the finished page. The gray pass takes that frame as its base:
  // without it, the A4 driver shows the base itself with the same complete waveform, so
  // blanking first only added refreshes that this one flashes away.
  if (request.cleanCoversImages && (request.gray || request.cleanPending)) {
    overlay();
    if (request.gray && request.grayWork) {
      renderer.displayBuffer(request.cleanMode, request.grayWork, request.grayContext);
    } else {
      renderer.displayBuffer(request.cleanMode);
    }
    return;
  }
  const bool blankImage = !request.directBase || request.cleanPending;
  if (blankImage) blank();
  // One refresh shows the blank area: a clean one when asked for, else a fast one. A fast
  // refresh after the clean one would send the frame the panel already shows.
  if (request.cleanPending) {
    renderer.displayBuffer(request.cleanMode);
  } else if (!request.directBase) {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
  if (blankImage) compose();
  overlay();
  if (request.gray) {
    renderer.displayGrayscaleBase(HalDisplay::FAST_REFRESH);
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
}

}  // namespace ImagePageRefresh
