#include "CoverRegionCache.h"

#include <GfxRenderer.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "CrossPointSettings.h"

uint32_t CoverRegionCache::keyFor(const char* path, const int x, const int y, const int width, const int height,
                                  const uint32_t extra) {
  uint32_t hash = 2166136261u;
  const auto mix = [&hash](const uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) hash = (hash ^ ((value >> shift) & 0xFFu)) * 16777619u;
  };
  for (const char* c = path; *c != '\0'; ++c) hash = (hash ^ static_cast<uint8_t>(*c)) * 16777619u;
  mix(static_cast<uint32_t>(x));
  mix(static_cast<uint32_t>(y));
  mix(static_cast<uint32_t>(width));
  mix(static_cast<uint32_t>(height));
  mix(extra);
  return hash;
}

uint32_t CoverRegionCache::fileKey(const char* path) {
  uint32_t hash = 2166136261u;
  for (const char* c = path; *c != '\0'; ++c) hash = (hash ^ static_cast<uint8_t>(*c)) * 16777619u;
  return hash != 0 ? hash : 1;
}

bool CoverRegionCache::holdsFile(const uint32_t file) const {
  if (file == 0) return false;
  const auto holds = [file](const Entry& entry) { return entry.valid && entry.file == file; };
  return std::any_of(entries.begin(), entries.end(), holds);
}

CoverRegionCache::Entry* CoverRegionCache::find(const uint32_t key) {
  const auto matches = [key](const Entry& entry) { return entry.valid && entry.key == key; };
  const auto found = std::find_if(entries.begin(), entries.end(), matches);
  return found == entries.end() ? nullptr : &*found;
}

void CoverRegionCache::invalidate() {
  poolUsed = 0;
  clock = 0;
  paintStart = 0;
  entries.fill(Entry{});
  forgetMissing();
}

void CoverRegionCache::noteMissing(const uint32_t file) {
  if (file == 0 || knownMissing(file)) return;
  missing[nextMissing] = file;
  nextMissing = static_cast<uint8_t>((nextMissing + 1) % missing.size());
}

bool CoverRegionCache::knownMissing(const uint32_t file) const {
  return file != 0 && std::find(missing.begin(), missing.end(), file) != missing.end();
}

void CoverRegionCache::forgetMissing() {
  missing.fill(0);
  nextMissing = 0;
}

CoverRegionCache::Entry* CoverRegionCache::oldest() {
  Entry* found = nullptr;
  for (Entry& entry : entries) {
    // A minimum search, not a predicate test.
    // cppcheck-suppress useStlAlgorithm
    if (entry.valid && (found == nullptr || entry.used < found->used)) found = &entry;
  }
  return found;
}

// Closes the gaps the forgotten covers left, the kept ones moving down in pool order.
void CoverRegionCache::compact() {
  size_t end = 0;
  for (;;) {
    Entry* next = nullptr;
    for (Entry& entry : entries) {
      // cppcheck-suppress useStlAlgorithm
      if (entry.valid && entry.offset >= end && (next == nullptr || entry.offset < next->offset)) next = &entry;
    }
    if (next == nullptr) break;
    if (next->offset != end) {
      memmove(poolBytes() + end, poolBytes() + next->offset, next->bytes);
      next->offset = end;
    }
    end += next->bytes;
  }
  poolUsed = end;
}

// Pool room for the packed pixels. A full pool first closes its gaps, then gives up
// the covers used longest ago, those of earlier paints. Before one of this paint would go,
// the new cover is left out: a paint's covers do not overlap, so they fit unless a cover
// is drawn in several places, and dropping one would only make the next paint decode it.
bool CoverRegionCache::reserve(Entry& entry, const size_t needed) {
  while (needed > poolCapacity - poolUsed) {
    compact();
    if (needed <= poolCapacity - poolUsed) break;
    Entry* const victim = oldest();
    if (victim == nullptr || victim->used > paintStart) return false;
    victim->valid = false;
    victim->greys.reset();
  }
  entry.offset = poolUsed;
  entry.bytes = needed;
  poolUsed += needed;
  return true;
}

bool CoverRegionCache::ensurePool() {
  if (pool) return true;
  if (poolFailed) return false;
  // Covers on one screen never overlap, so three screens' worth hold those of three pages;
  // each region may widen by one byte per physical row.
  const int maxSide = std::max(renderer.getScreenWidth(), renderer.getScreenHeight());
  const size_t screen = renderer.getRegionByteSize(0, 0, renderer.getScreenWidth(), renderer.getScreenHeight());
  poolCapacity = 3 * screen + MAX_SLOTS * static_cast<size_t>(maxSide);
  pool = makePsramByteBufferNoThrow(poolCapacity);
  if (!pool) {
    LOG_ERR("COVER", "PSRAM cover cache unavailable (%u bytes); drawing from SD", unsigned(poolCapacity));
    poolFailed = true;
    return false;
  }
  return true;
}

bool CoverRegionCache::sameView() {
  const int nowOrientation = static_cast<int>(renderer.getOrientation());
  const bool nowInverted = SETTINGS.screenInverted != 0;
  // Even a one-pixel shift changes the alignment of the saved edge bits.
  if (nowOrientation == orientation && nowInverted == inverted && viewportX == renderer.getViewportX() &&
      viewportY == renderer.getViewportY() && screenWidth == renderer.getScreenWidth() &&
      screenHeight == renderer.getScreenHeight()) {
    return true;
  }
  viewportX = renderer.getViewportX();
  viewportY = renderer.getViewportY();
  screenWidth = renderer.getScreenWidth();
  screenHeight = renderer.getScreenHeight();
  invalidate();
  orientation = nowOrientation;
  inverted = nowInverted;
  return false;
}

bool CoverRegionCache::restore(const uint32_t key) {
  if (!pool || !sameView() || renderer.isStripTargetActive() || renderer.isTextClipActive() ||
      renderer.isFontCacheScanning()) {
    return false;
  }
  Entry* const found = find(key);
  if (found == nullptr) return false;
  Entry& entry = *found;
  if (!renderer.copyBufferToRegion(entry.x, entry.y, entry.width, entry.height, poolBytes() + entry.offset, entry.bytes,
                                   GfxRenderer::RegionEdges::Preserve)) {
    return false;
  }
  renderer.restoreToneImage(entry.greys);
  entry.used = ++clock;
  return true;
}

void CoverRegionCache::store(const uint32_t key, const int x, const int y, const int width, const int height,
                             const uint32_t file) {
  // Only cache complete tiles from the main framebuffer.
  if (x < 0 || y < 0 || width <= 0 || height <= 0 || width > renderer.getScreenWidth() - x ||
      height > renderer.getScreenHeight() - y || renderer.isStripTargetActive() || renderer.isTextClipActive() ||
      renderer.isFontCacheScanning()) {
    return;
  }
  if (!ensurePool()) return;
  sameView();
  const size_t needed = renderer.getRegionByteSize(x, y, width, height);
  if (needed == 0 || needed > poolCapacity) return;
  // The same key again, else a free entry, else the one used longest ago.
  Entry* target = find(key);
  for (size_t i = 0; target == nullptr && i < entries.size(); i++) {
    if (!entries[i].valid) target = &entries[i];
  }
  if (target == nullptr) target = oldest();
  Entry& entry = *target;
  // Its own room again when the cover fits it (the same key, at the same place), else it
  // is forgotten and its room goes back to the pool.
  const bool fits = entry.valid && entry.key == key && needed <= entry.bytes;
  entry.valid = false;
  entry.greys.reset();
  if (!fits && !reserve(entry, needed)) return;
  if (!renderer.copyRegionToBuffer(x, y, width, height, poolBytes() + entry.offset, needed)) return;
  entry.x = static_cast<int16_t>(x);
  entry.y = static_cast<int16_t>(y);
  entry.width = static_cast<int16_t>(width);
  entry.height = static_cast<int16_t>(height);
  entry.key = key;
  entry.file = file;
  entry.greys = renderer.toneImage(x, y, width, height);
  entry.used = ++clock;
  entry.valid = true;
}
