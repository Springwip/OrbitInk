#pragma once

#include <Memory.h>
#include <ToneLayer.h>

#include <array>
#include <cstddef>
#include <cstdint>

class GfxRenderer;

// PSRAM snapshots of covers already drawn into the framebuffer, so a repaint copies them
// back instead of reading and decoding their BMPs from the SD card again.
//
// Unlike HomeCoverCache, a restore only writes the rect's own pixels: the framebuffer
// stores 8 pixels per byte, and a raw region copy would also bring back whatever sat
// beside the cover in its edge bytes when it was stored (a selection ring, a title that
// changed since). The renderer masks those edge bytes on restore.
//
// Owners create one only when psramHeapAvailable(); the pool is allocated on the first
// store() and freed with the object. Every call runs on the render task.
//
// A full cache gives up the cover used longest ago, and never one of the paint under way
// while an older one is left: an owner that paints several screens from one cache calls
// beginPaint() at the start of each.
class CoverRegionCache {
 public:
  // The covers of about three screens, which is also what the pool holds.
  static constexpr size_t MAX_SLOTS = 32;

  explicit CoverRegionCache(GfxRenderer& renderer) : renderer(renderer) {}
  CoverRegionCache(const CoverRegionCache&) = delete;
  CoverRegionCache& operator=(const CoverRegionCache&) = delete;

  // Forgets every cover (the pool is kept).
  void invalidate();
  // A full paint starts: what it stores or restores outlives the covers of earlier paints.
  void beginPaint() { paintStart = clock; }
  // Paints the cover stored under key back where it was drawn; false: draw it, then store().
  bool restore(uint32_t key);
  // Records what the framebuffer now shows in the rect under key, which must stand for
  // everything that decides those pixels (keyFor()). Store real covers only, never a
  // placeholder for a file that may appear later under the same path. file, when set, is
  // the fileKey() of the cover's file, for holdsFile().
  void store(uint32_t key, int x, int y, int width, int height, uint32_t file = 0);
  // Whether a cover drawn from that file is held: the file was there when it was painted.
  bool holdsFile(uint32_t file) const;

  // The files a paint found missing or unreadable, by fileKey(): their placeholder then
  // costs no failed open on each later paint. The owner forgets them whenever a cover
  // file may have appeared; invalidate() does too.
  void noteMissing(uint32_t file);
  bool knownMissing(uint32_t file) const;
  void forgetMissing();

  // FNV-1a of a cover path and the slot it is drawn into; extra tells other drawing apart.
  static uint32_t keyFor(const char* path, int x, int y, int width, int height, uint32_t extra = 0);
  // FNV-1a of a cover path alone, never 0.
  static uint32_t fileKey(const char* path);

 private:
  struct Entry {
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
    uint32_t key = 0;
    uint32_t file = 0;
    size_t offset = 0;
    size_t bytes = 0;
    uint32_t used = 0;  // the clock at its last store() or restore()
    bool valid = false;
    ToneLayer::ImageRef greys;  // the cover in 16 levels, on the panels that show them
  };

  Entry* find(uint32_t key);
  Entry* oldest();
  bool reserve(Entry& entry, size_t needed);
  void compact();
  bool ensurePool();
  bool sameView();
  // The pool as bytes: cppcheck cannot see through HeapByteBuffer and takes get() for void*.
  uint8_t* poolBytes() const { return static_cast<uint8_t*>(pool.get()); }

  GfxRenderer& renderer;
  HeapByteBuffer pool;
  size_t poolCapacity = 0;
  size_t poolUsed = 0;
  std::array<Entry, MAX_SLOTS> entries{};
  std::array<uint32_t, 16> missing{};  // 0: free; the oldest goes first
  uint8_t nextMissing = 0;
  int orientation = -1;
  int viewportX = 0;
  int viewportY = 0;
  int screenWidth = 0;
  int screenHeight = 0;
  bool inverted = false;
  bool poolFailed = false;
  uint32_t clock = 0;
  uint32_t paintStart = 0;
};
