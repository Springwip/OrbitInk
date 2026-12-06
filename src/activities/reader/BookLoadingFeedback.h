#pragma once

#include <cstdint>

class GfxRenderer;

// Passed by value through the loader/reader handoff. Check only between loading
// stages, while the framebuffer is available and before painting page contents.
class BookLoadingFeedback {
  bool pending = false;
  // A quiet open: the Loading notice costs a blocking panel refresh, so it is
  // shown only once the open has lasted this long. Zero shows it at the next check.
  uint16_t quietMs = 0;
  unsigned long startedAtMs = 0;

 public:
  void start();
  // Keep the pending Loading notice back unless the open outlasts quietForMs,
  // counted from start(). Indexing notices are never held back.
  void showOnlyIfSlow(const uint16_t quietForMs) { quietMs = quietForMs; }
  void finish() { pending = false; }
  bool showIfPending(GfxRenderer& renderer);
  void showIndexing(GfxRenderer& renderer);
};
