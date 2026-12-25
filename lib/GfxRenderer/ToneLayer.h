#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "../Memory/Memory.h"

// The greys of an interface screen on a panel that shows 16 levels (Metalio E-Ink 4 Plus).
// The screen is still drawn in the 1-bit framebuffer; the layer only remembers which areas
// take a grey paper (surfaces, under black text) or a grey ink (rules, quiet text). compose()
// turns both into a 16-level image when the frame is sent, so the framebuffer alone stays a
// complete black and white screen. Coordinates are the panel's; levels go from 0 (white) to
// 15 (black), in sixteenths for the ends of a gradient.
class ToneLayer {
 public:
  static constexpr int kFull = 16;  // sixteenths in one level

  // How a surface's level changes across it: `from` at the first point, `via` at `viaPercent`
  // of the way and `to` at the second one, and beyond. A radial fade goes from its centre, the
  // first point, to the ellipse whose horizontal and vertical radii are the second one.
  struct Fade {
    int16_t x0 = 0;
    int16_t y0 = 0;
    int16_t x1 = 0;
    int16_t y1 = 0;
    uint8_t from = 0;
    uint8_t via = 0;
    uint8_t to = 0;
    uint8_t viaPercent = 0;
    bool radial = false;
  };

  struct Area {
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
  };

  // A picture in 16 levels, in the panel's frame. Shared with the caches that keep a cover's
  // pixels, so that a cover painted back from memory keeps its greys.
  struct Image {
    Area area;
    HeapByteBuffer levels;  // 4 bits per pixel, high nibble = left pixel
    uint32_t hash = 0;      // of the area and the levels
    int rowBytes() const { return (area.width + 1) / 2; }
    void put(int x, int y, uint8_t level);  // x, y inside the area
    void seal();                            // computes the hash, once every pixel is set
  };
  using ImageRef = std::shared_ptr<const Image>;

  void clear();
  bool empty() const { return ops_.empty() && !contoured_; }

  // Grey paper: the area's white pixels, `radius` px corners left out.
  void surface(const Area& area, uint8_t level, uint8_t radius = 0);
  void surface(const Area& area, const Fade& fade, uint8_t radius = 0);
  // Paper made darker by `opacity` / 255 of black, whatever its grey: a shadow.
  void shade(const Area& area, uint8_t opacity);
  // Grey ink: the area's black pixels.
  void ink(const Area& area, uint8_t level);
  // A picture, over whatever the framebuffer has there.
  void image(const ImageRef& picture);
  // The last picture drawn inside that area, if any.
  ImageRef imageIn(const Area& area) const;
  // Back to white paper and black ink, `radius` px corners left out: what a fill does to the
  // greys it is drawn over. Without greys there, nothing.
  void reset(const Area& area, uint8_t radius = 0);

  // Smooth text: the 16-level contours of the glyphs drawn in the framebuffer. False without the
  // memory for a `widthBytes` x `height` panel: the text then stays in black and white.
  bool openContours(int widthBytes, int height);
  // How black that pixel's text is, 1 to 15; 0 for none. After openContours(), inside the panel.
  void contour(int x, int y, uint8_t blackness);
  uint8_t contourAt(int x, int y) const;
  // The framebuffer's area was inverted.
  void invertContours(const Area& area);
  // From this level a contour is a black pixel in the framebuffer.
  static constexpr uint8_t kContourBlack = 7;

  // The 16-level image of `bw` (1 bit per pixel, set = white, `widthBytes` per row) into `out`
  // (4 bits per pixel, high nibble = left pixel, 4 * widthBytes per row).
  // False without the memory for a row.
  bool compose(const uint8_t* bw, int widthBytes, int height, uint8_t* out) const;
  // Changes when the grey areas do.
  uint32_t signature() const;

 private:
  enum class Kind : uint8_t { Surface, Fade, Shade, Ink, Image, Reset };
  struct Op {
    Area area;
    Kind kind;
    uint8_t level = 0;
    uint8_t radius = 0;
    Fade fade{};
    ImageRef picture{};
  };
  void add(const Op& op);
  // One row of an area's levels, for its white and black pixels.
  void paintRow(const Op& op, int y, int width, uint8_t* paper, uint8_t* ink) const;
  void clearContours(const Area& area);
  // The part of the area inside the contour plane, as [x0, x1) x [y0, y1).
  struct Bounds {
    int x0, y0, x1, y1;
  };
  Bounds contourBounds(const Area& area) const;

  std::vector<Op> ops_;
  HeapByteBuffer contours_;  // 4 bits per pixel, like the composed image
  int contourRow_ = 0;       // bytes
  int contourHeight_ = 0;
  bool contoured_ = false;  // a glyph was drawn since the last clear()

 public:
  // The layer as it was before something was drawn over an area.
  class Patch {
    friend class ToneLayer;
    std::vector<Op> ops;
    Area area;
    HeapByteBuffer contours;  // the area's rows, from an even column
    bool contoured = false;
  };
  Patch save(const Area& area) const;
  void restore(Patch& patch);
};
