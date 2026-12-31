#include "ToneLayer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace {
// More areas than any screen has; past it a screen keeps its first greys.
constexpr size_t kMaxOps = 240;
constexpr uint8_t kBlack = 15;

// 4 x 4 ordered dither for the levels between two greys of a fade.
constexpr uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

bool isWhite(const uint8_t* row, const int x) { return (row[x >> 3] & (0x80 >> (x & 7))) != 0; }

void putLevel(uint8_t* row, const int x, const uint8_t level) {
  uint8_t& pair = row[x >> 1];
  pair = (x & 1) ? static_cast<uint8_t>((pair & 0xF0) | level) : static_cast<uint8_t>((pair & 0x0F) | (level << 4));
}

// Eight black and white pixels as levels, four bytes in screen order.
const uint8_t* plainLevels(const uint8_t bits) {
  static const auto table = [] {
    std::array<uint8_t, 256 * 4> levels{};
    for (int value = 0; value < 256; ++value)
      for (int x = 0; x < 8; ++x)
        if (!(value & (0x80 >> x))) levels[value * 4 + x / 2] |= (x & 1) ? kBlack : kBlack << 4;
    return levels;
  }();
  return table.data() + bits * 4;
}

// Whether eight pixels have white paper and black ink.
bool isPlain(const uint8_t* paper, const uint8_t* ink) {
  static constexpr uint8_t kPlainInk[8] = {kBlack, kBlack, kBlack, kBlack, kBlack, kBlack, kBlack, kBlack};
  static constexpr uint8_t kPlainPaper[8] = {};
  return std::memcmp(paper, kPlainPaper, 8) == 0 && std::memcmp(ink, kPlainInk, 8) == 0;
}

HeapByteBuffer toneBytes(const size_t bytes) {
#ifdef SIMULATOR
  return makeHeapByteBufferNoThrow(bytes);
#else
  return makePsramByteBufferNoThrow(bytes);
#endif
}

// The level of a fade `at` of the way (0 to 1), in sixteenths.
int fadeLevel(const ToneLayer::Fade& fade, const float at) {
  const float via = fade.viaPercent * 0.01f;
  if (at <= 0.0f) return fade.from;
  if (at >= 1.0f) return fade.to;
  const float level = at < via ? fade.from + (fade.via - fade.from) * at / via
                               : fade.via + (fade.to - fade.via) * (at - via) / (1.0f - via);
  return static_cast<int>(level + 0.5f);
}

// Whether a pixel lies in the corner a rounded area leaves out.
bool outsideCorner(const ToneLayer::Area& a, const int radius, const int x, const int y) {
  const int dx = std::max({a.x + radius - x, x - (a.x + a.width - 1 - radius), 0});
  const int dy = std::max({a.y + radius - y, y - (a.y + a.height - 1 - radius), 0});
  return dx > 0 && dy > 0 && dx * dx + dy * dy > radius * radius;
}
}  // namespace

void ToneLayer::add(const Op& op) {
  if (op.area.width <= 0 || op.area.height <= 0 || ops_.size() >= kMaxOps) return;
  ops_.push_back(op);
}

void ToneLayer::surface(const Area& area, const uint8_t level, const uint8_t radius) {
  add({area, Kind::Surface, level, radius});
}

void ToneLayer::surface(const Area& area, const Fade& fade, const uint8_t radius) {
  add({area, Kind::Fade, 0, radius, fade});
}

void ToneLayer::shade(const Area& area, const uint8_t opacity) { add({area, Kind::Shade, opacity}); }

void ToneLayer::ink(const Area& area, const uint8_t level) { add({area, Kind::Ink, level}); }

void ToneLayer::clear() {
  ops_.clear();
  if (contoured_) std::memset(contours_.get(), 0, static_cast<size_t>(contourRow_) * contourHeight_);
  contoured_ = false;
}

bool ToneLayer::openContours(const int widthBytes, const int height) {
  if (!contours_) {
    const size_t bytes = static_cast<size_t>(widthBytes) * 4 * height;
    contours_ = toneBytes(bytes);
    if (!contours_) return false;
    std::memset(contours_.get(), 0, bytes);
    contourRow_ = widthBytes * 4;
    contourHeight_ = height;
  }
  contoured_ = true;
  return true;
}

void ToneLayer::contour(const int x, const int y, const uint8_t blackness) {
  putLevel(contours_.get() + y * contourRow_, x, blackness);
}

uint8_t ToneLayer::contourAt(const int x, const int y) const {
  const uint8_t pair = contours_[static_cast<size_t>(y) * contourRow_ + (x >> 1)];
  return (x & 1) ? pair & 0x0F : pair >> 4;
}

ToneLayer::Bounds ToneLayer::contourBounds(const Area& area) const {
  return {std::max<int>(area.x, 0), std::max<int>(area.y, 0), std::min<int>(area.x + area.width, contourRow_ * 2),
          std::min<int>(area.y + area.height, contourHeight_)};
}

void ToneLayer::clearContours(const Area& area) {
  if (!contoured_) return;
  const Bounds b = contourBounds(area);
  if (b.x0 >= b.x1) return;
  for (int y = b.y0; y < b.y1; ++y) {
    uint8_t* row = contours_.get() + y * contourRow_;
    int from = b.x0;
    int to = b.x1;
    if (from & 1) putLevel(row, from++, 0);
    if (to > from && (to & 1)) putLevel(row, --to, 0);
    if (to > from) std::memset(row + from / 2, 0, (to - from) / 2);
  }
}

void ToneLayer::invertContours(const Area& area) {
  if (!contoured_) return;
  const Bounds b = contourBounds(area);
  for (int y = b.y0; y < b.y1; ++y)
    for (int x = b.x0; x < b.x1; ++x)
      if (const uint8_t level = contourAt(x, y)) contour(x, y, static_cast<uint8_t>(kBlack - level));
}

void ToneLayer::reset(const Area& area, const uint8_t radius) {
  clearContours(area);
  const auto meets = [&area](const Area& other) {
    return other.x < area.x + area.width && area.x < other.x + other.width && other.y < area.y + area.height &&
           area.y < other.y + other.height;
  };
  const auto inside = [](const Area& inner, const Area& outer) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
           inner.y + inner.height <= outer.y + outer.height;
  };
  if (radius == 0) {
    // What the fill covers whole is gone; most fills find nothing else.
    const auto covered = [&](const Op& op) { return inside(op.area, area); };
    ops_.erase(std::remove_if(ops_.begin(), ops_.end(), covered), ops_.end());
  }
  for (auto op = ops_.rbegin(); op != ops_.rend(); ++op) {
    if (!meets(op->area)) continue;
    // Already plain there: a rounded box is filled piece by piece.
    if (op->kind == Kind::Reset && inside(area, op->area)) return;
    add({area, Kind::Reset, 0, radius});
    return;
  }
}

ToneLayer::Patch ToneLayer::save(const Area& area) const {
  Patch patch;
  patch.ops = ops_;
  patch.area = area;
  patch.contoured = contoured_;
  if (!contoured_) return patch;
  const Bounds b = contourBounds(area);
  if (b.x0 >= b.x1 || b.y0 >= b.y1) return patch;
  const int first = b.x0 / 2;
  const int bytes = (b.x1 + 1) / 2 - first;
  patch.contours = toneBytes(static_cast<size_t>(bytes) * (b.y1 - b.y0));
  if (!patch.contours) return patch;  // the text comes back in black and white
  for (int y = b.y0; y < b.y1; ++y)
    std::memcpy(patch.contours.get() + (y - b.y0) * bytes, contours_.get() + y * contourRow_ + first, bytes);
  return patch;
}

void ToneLayer::restore(Patch& patch) {
  ops_ = std::move(patch.ops);
  if (contoured_) {
    clearContours(patch.area);
    const Bounds b = contourBounds(patch.area);
    if (patch.contours && b.x0 < b.x1 && b.y0 < b.y1) {
      const int first = b.x0 / 2;
      const int bytes = (b.x1 + 1) / 2 - first;
      for (int y = b.y0; y < b.y1; ++y)
        std::memcpy(contours_.get() + y * contourRow_ + first, patch.contours.get() + (y - b.y0) * bytes, bytes);
    }
  }
  // Every glyph drawn since save() was inside the area.
  contoured_ = patch.contoured;
}

void ToneLayer::image(const ImageRef& picture) {
  if (picture) add({picture->area, Kind::Image, 0, 0, {}, picture});
}

ToneLayer::ImageRef ToneLayer::imageIn(const Area& area) const {
  for (auto op = ops_.rbegin(); op != ops_.rend(); ++op) {
    if (op->kind == Kind::Image && op->area.x >= area.x && op->area.y >= area.y &&
        op->area.x + op->area.width <= area.x + area.width && op->area.y + op->area.height <= area.y + area.height) {
      return op->picture;
    }
  }
  return nullptr;
}

void ToneLayer::Image::put(const int x, const int y, const uint8_t level) {
  putLevel(levels.get() + y * rowBytes(), x, level);
}

void ToneLayer::Image::seal() {
  hash = 2166136261u;
  const size_t bytes = static_cast<size_t>(rowBytes()) * area.height;
  for (size_t i = 0; i < bytes; ++i) hash = (hash ^ levels[i]) * 16777619u;
}

void ToneLayer::paintRow(const Op& op, const int y, const int width, uint8_t* paper, uint8_t* ink) const {
  const Area& a = op.area;
  const int x0 = std::max<int>(a.x, 0);
  const int x1 = std::min<int>(a.x + a.width, width);
  if (op.kind == Kind::Image) {
    const uint8_t* levels = op.picture->levels.get() + (y - a.y) * op.picture->rowBytes();
    for (int x = x0; x < x1; ++x) {
      const uint8_t pair = levels[(x - a.x) / 2];
      paper[x] = ink[x] = ((x - a.x) & 1) ? pair & 0x0F : pair >> 4;
    }
    return;
  }
  if (op.kind == Kind::Ink) {
    std::memset(ink + x0, op.level, std::max(x1 - x0, 0));
    return;
  }
  const Fade& fade = op.fade;
  // Along a row a linear fade advances by a fixed step, and an ellipse only needs its x.
  const float dx = static_cast<float>(fade.x1 - fade.x0);
  const float dy = static_cast<float>(fade.y1 - fade.y0);
  const float length = std::max(1.0f, dx * dx + dy * dy);
  const float ny = static_cast<float>(y - fade.y0) / std::max<float>(1.0f, fade.y1);
  for (int x = x0; x < x1; ++x) {
    if (op.radius > 0 && outsideCorner(a, op.radius, x, y)) continue;
    int level = op.level;
    switch (op.kind) {
      case Kind::Reset:
        paper[x] = 0;
        ink[x] = kBlack;
        continue;
      case Kind::Shade:
        level = paper[x] * kFull + (kBlack - paper[x]) * kFull * op.level / 255;
        break;
      case Kind::Fade:
        if (fade.radial) {
          const float nx = static_cast<float>(x - fade.x0) / std::max<float>(1.0f, fade.x1);
          level = fadeLevel(fade, std::sqrt(nx * nx + ny * ny));
        } else {
          level = fadeLevel(fade, ((x - fade.x0) * dx + (y - fade.y0) * dy) / length);
        }
        break;
      default:
        break;
    }
    paper[x] = static_cast<uint8_t>(std::clamp((level + kBayer[y & 3][x & 3]) / kFull, 0, 15));
  }
}

bool ToneLayer::compose(const uint8_t* bw, const int widthBytes, const int height, uint8_t* out) const {
  const int width = widthBytes * 8;
  // One row of the paper's levels, then one of the ink's.
  auto levels = makeUniqueNoThrow<uint8_t[]>(static_cast<size_t>(width) * 2);
  if (!levels) return false;
  uint8_t* paper = levels.get();
  uint8_t* ink = paper + width;
  bool plainRow = false;  // paper white and ink black, as most rows have them
  for (int y = 0; y < height; ++y) {
    if (!plainRow) {
      std::memset(paper, 0, width);
      std::memset(ink, kBlack, width);
      plainRow = true;
    }
    for (const Op& op : ops_) {
      if (y < op.area.y || y >= op.area.y + op.area.height) continue;
      plainRow = false;
      paintRow(op, y, width, paper, ink);
    }

    const uint8_t* src = bw + y * widthBytes;
    const uint8_t* contours = contoured_ && y < contourHeight_ ? contours_.get() + y * contourRow_ : nullptr;
    uint8_t* dst = out + static_cast<size_t>(y) * widthBytes * 4;
    const auto levelAt = [&](const int x) -> uint8_t {
      const bool white = isWhite(src, x);
      const uint8_t plain = white ? paper[x] : ink[x];
      if (!contours) return plain;
      const uint8_t pair = contours[x >> 1];
      const int black = (x & 1) ? pair & 0x0F : pair >> 4;
      // A contour that no longer matches its pixel was drawn over.
      if (black == 0 || (black >= kContourBlack) == white) return plain;
      return static_cast<uint8_t>((paper[x] * (kBlack - black) + ink[x] * black + kBlack / 2) / kBlack);
    };
    // Eight pixels at a time: without greys they come from the table.
    for (int x = 0; x < width; x += 8) {
      uint32_t edges = 0;
      if (contours) std::memcpy(&edges, contours + x / 2, sizeof(edges));
      if (edges == 0 && (plainRow || isPlain(paper + x, ink + x))) {
        std::memcpy(dst + x / 2, plainLevels(src[x / 8]), 4);
        continue;
      }
      for (int at = x; at < x + 8; at += 2) dst[at >> 1] = static_cast<uint8_t>(levelAt(at) << 4 | levelAt(at + 1));
    }
  }
  return true;
}

uint32_t ToneLayer::signature() const {
  uint32_t hash = 2166136261u;
  const auto mix = [&hash](const uint32_t value) { hash = (hash ^ value) * 16777619u; };
  for (const Op& op : ops_) {
    mix(static_cast<uint16_t>(op.area.x) | static_cast<uint32_t>(static_cast<uint16_t>(op.area.y)) << 16);
    mix(static_cast<uint16_t>(op.area.width) | static_cast<uint32_t>(static_cast<uint16_t>(op.area.height)) << 16);
    mix(static_cast<uint32_t>(op.kind) | static_cast<uint32_t>(op.level) << 8 | static_cast<uint32_t>(op.radius) << 16);
    if (op.kind == Kind::Fade) {
      const Fade& f = op.fade;
      mix(static_cast<uint16_t>(f.x0) | static_cast<uint32_t>(static_cast<uint16_t>(f.y0)) << 16);
      mix(static_cast<uint16_t>(f.x1) | static_cast<uint32_t>(static_cast<uint16_t>(f.y1)) << 16);
      mix(f.from | static_cast<uint32_t>(f.via) << 8 | static_cast<uint32_t>(f.to) << 16 |
          static_cast<uint32_t>(f.viaPercent) << 24);
    }
    if (op.picture) mix(op.picture->hash);
  }
  if (contoured_) {
    const size_t bytes = static_cast<size_t>(contourRow_) * contourHeight_;
    const auto* words = reinterpret_cast<const uint32_t*>(contours_.get());
    for (size_t i = 0; i < bytes / sizeof(uint32_t); ++i) mix(words[i]);
  }
  return hash;
}
