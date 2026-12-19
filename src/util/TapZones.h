#pragma once

// The page as three rows of three zones (CrossMux tap zones, MIT), numbered row by row from
// the top left as the reader is held: 0 1 2 / 3 4 5 / 6 7 8. Coordinates are the renderer's
// logical ones, so the grid turns with the screen orientation.
namespace TapZones {

inline int index(const int x, const int y, const int width, const int height) {
  if (width <= 0 || height <= 0) return 4;
  const int column = x < width / 3 ? 0 : x < (width * 2) / 3 ? 1 : 2;
  const int row = y < height / 3 ? 0 : y < (height * 2) / 3 ? 1 : 2;
  return row * 3 + column;
}

}  // namespace TapZones
