#pragma once

// JpegToBmpConverter's full-screen covers size themselves from the display; the cover
// thumbnail tests never take that path.
struct CoverTestDisplay {
  int getDisplayWidth() const { return 480; }
  int getDisplayHeight() const { return 800; }
};

inline CoverTestDisplay display;
