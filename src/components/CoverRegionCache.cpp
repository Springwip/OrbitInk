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
      memmove(poolBytes() + end, poolBytes() + next->offset, 2 * next->bytes);
      next->offset = end;
    }
    end += 2 * next->bytes;
  }
  poolUsed = end;
}

// Pool room for the entry's two halves. A full pool first closes its gaps, then gives up
// the covers used longest ago, those of earlier paints. Before one of this paint would go,
// the new cover is left out: a paint's covers do not overlap, so they fit unless a cover
// is drawn in several places, and dropping one would only make the next paint decode it.
bool CoverRegionCache::reserve(Entry& entry, const size_t needed) {
  while (2 * needed > poolCapacity - poolUsed) {
    compact();
    if (2 * needed <= poolCapacity - poolUsed) break;
    Entry* const victim = oldest();
    if (victim == nullptr || victim->used > paintStart) return false;
    victim->valid = false;
  }
  entry.offset = poolUsed;
  entry.bytes = needed;
  poolUsed += 2 * needed;
  return true;
}

bool CoverRegionCache::ensurePool() {
  if (pool) return true;
  if (poolFailed) return false;
  // Covers on one screen never overlap, so three screens' worth hold those of three pages;
  // each region may widen by one byte per physical row. Pixels and mask take one budget each.
  const int maxSide = std::max(renderer.getScreenWidth(), renderer.getScreenHeight());
  const size_t screen = renderer.getRegionByteSize(0, 0, renderer.getScreenWidth(), renderer.getScreenHeight());
  poolCapacity = 2 * (3 * screen + MAX_SLOTS * static_cast<size_t>(maxSide));
  scratchCapacity = screen + static_cast<size_t>(maxSide);
  pool = makePsramByteBufferNoThrow(poolCapacity);
  scratch = makePsramByteBufferNoThrow(scratchCapacity);
  if (!pool || !scratch) {
    LOG_ERR("COVER", "PSRAM cover cache unavailable (%u + %u bytes); drawing from SD", unsigned(poolCapacity),
            unsigned(scratchCapacity));
    pool.reset();
    scratch.reset();
    poolFailed = true;
    return false;
  }
  return true;
}

bool CoverRegionCache::sameView() {
  const int nowOrientation = static_cast<int>(renderer.getOrientation());
  const bool nowInverted = SETTINGS.screenInverted != 0;
  if (nowOrientation == orientation && nowInverted == inverted) return true;
  invalidate();
  orientation = nowOrientation;
  inverted = nowInverted;
  return false;
}

bool CoverRegionCache::restore(const uint32_t key) {
  if (!pool || !sameView()) return false;
  Entry* const found = find(key);
  if (found == nullptr) return false;
  Entry& entry = *found;
  const int x = entry.x;
  const int y = entry.y;
  const int width = entry.width;
  const int height = entry.height;
  const size_t needed = renderer.getRegionByteSize(x, y, width, height);
  if (needed == 0 || needed > entry.bytes || needed > scratchCapacity) return false;
  uint8_t* const current = scratch.get();
  const uint8_t* const pixels = poolBytes() + entry.offset;
  const uint8_t* const mask = pixels + entry.bytes;
  if (!renderer.copyRegionToBuffer(x, y, width, height, current, needed)) return false;
  for (size_t i = 0; i < needed; i++) current[i] = static_cast<uint8_t>((current[i] & ~mask[i]) | pixels[i]);
  if (!renderer.copyBufferToRegion(x, y, width, height, current, needed)) return false;
  entry.used = ++clock;
  return true;
}

void CoverRegionCache::store(const uint32_t key, const int x, const int y, const int width, const int height,
                             const uint32_t file) {
  if (!ensurePool()) return;
  sameView();
  const size_t needed = renderer.getRegionByteSize(x, y, width, height);
  if (needed == 0 || needed > scratchCapacity) return;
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
  if (!fits && !reserve(entry, needed)) return;
  uint8_t* const original = scratch.get();
  uint8_t* const pixels = poolBytes() + entry.offset;
  uint8_t* const mask = pixels + entry.bytes;
  if (!renderer.copyRegionToBuffer(x, y, width, height, original, needed)) return;
  // The rect's own bits are the ones a black fill and a white fill set differently.
  renderer.fillRect(x, y, width, height, true);
  renderer.copyRegionToBuffer(x, y, width, height, mask, needed);
  renderer.fillRect(x, y, width, height, false);
  renderer.copyRegionToBuffer(x, y, width, height, pixels, needed);
  for (size_t i = 0; i < needed; i++) {
    mask[i] ^= pixels[i];
    pixels[i] = original[i] & mask[i];
  }
  if (!renderer.copyBufferToRegion(x, y, width, height, original, needed)) return;
  entry.x = static_cast<int16_t>(x);
  entry.y = static_cast<int16_t>(y);
  entry.width = static_cast<int16_t>(width);
  entry.height = static_cast<int16_t>(height);
  entry.key = key;
  entry.file = file;
  entry.used = ++clock;
  entry.valid = true;
}
