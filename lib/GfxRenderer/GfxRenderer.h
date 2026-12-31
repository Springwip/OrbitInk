#pragma once

#include <EpdFontFamily.h>
#include <HalDisplay.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace BidiUtils {
// Paragraph base direction for the Unicode BiDi algorithm (UAX#9).
// AUTO: scan text for first strong directional character (P2/P3 rules)
// LTR:  force left-to-right paragraph embedding level
// RTL:  force right-to-left paragraph embedding level
enum class BidiBaseDir : signed char { AUTO = -1, LTR = 0, RTL = 1 };
}  // namespace BidiUtils

class FontCacheManager;
class SdCardFont;

#include <array>
#include <cassert>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "../ScreenCalibration/ScreenInsets.h"
#include "Bitmap.h"
#include "ToneLayer.h"

namespace glyphBitmap {
struct Frame;
}

// The interface's 16-level greys (ToneLayer.h): the Metalio E-Ink 4 Plus style only.
#ifndef ORBITINK_UI_TONES
#if ORBITINK_UI_DENSITY_HIGH && (!defined(ORBITINK_METALIO_GRAYSCALE) || ORBITINK_METALIO_GRAYSCALE)
#define ORBITINK_UI_TONES 1
#else
#define ORBITINK_UI_TONES 0
#endif
#endif

// Single-pass gray-plane rendering needs two whole planes, which only PSRAM
// boards retain; C3 builds compile the pair target out entirely.
#ifndef ORBITINK_GFX_GRAY_PAIR
#if defined(FREEINK_FB_PSRAM) || defined(BOARD_HAS_PSRAM) || defined(SIMULATOR) || defined(ORBITINK_MEMORY_TEST)
#define ORBITINK_GFX_GRAY_PAIR 1
#else
#define ORBITINK_GFX_GRAY_PAIR 0
#endif
#endif

// Color representation: uint8_t mapped to 4x4 Bayer matrix dithering levels
// 0 = transparent, 1-16 = gray levels (white to black)
enum Color : uint8_t { Clear = 0x00, White = 0x01, LightGray = 0x05, DarkGray = 0x0A, Black = 0x10 };

class GfxRenderer {
#ifdef SIMULATOR
  friend struct UpstreamFeatureSmokeTest;
#endif
 public:
  enum RenderMode { BW, GRAYSCALE_LSB, GRAYSCALE_MSB };

  // Logical screen orientation from the perspective of callers
  enum Orientation {
    Portrait,                  // 480x800 logical coordinates (current default)
    LandscapeClockwise,        // 800x480 logical coordinates, rotated 180° (swap top/bottom)
    PortraitInverted,          // 480x800 logical coordinates, inverted
    LandscapeCounterClockwise  // 800x480 logical coordinates, native panel orientation
  };

 private:
  // Logical viewport. Screens are laid out for designInsets (the device's
  // default calibration). When the reader declares a wider hidden border, the
  // surplus moves the logical origin and shrinks the logical size, so every
  // screen keeps its default geometry inside what the glass shows.
  // calibrationInsets is the saved calibration; viewableInsets is what layout
  // sees (calibration minus the surplus). fullPanel_ turns the viewport off
  // for the calibration screen, which must reach the whole panel.
  ScreenInsets calibrationInsets;
  ScreenInsets designInsets;
  ScreenInsets viewableInsets;
  bool fullPanel_ = false;
  int viewportX_ = 0;  // logical origin offset, current orientation
  int viewportY_ = 0;
  int viewportShrinkW_ = 0;  // logical width/height lost to the surplus
  int viewportShrinkH_ = 0;
  // Logical size while a surplus is active: pixels outside it would land in
  // the hidden border, which the panel bounds alone no longer catch.
  bool viewportActive_ = false;
  int viewportW_ = 0;
  int viewportH_ = 0;
  bool outsideViewport(int x, int y) const {
    return viewportActive_ && (static_cast<unsigned>(x) >= static_cast<unsigned>(viewportW_) ||
                               static_cast<unsigned>(y) >= static_cast<unsigned>(viewportH_));
  }
  void updateViewport();
  // Logical point to physical panel pixel, through the viewport.
  inline void toPhysical(int x, int y, int* phyX, int* phyY) const;
  static constexpr size_t BW_BUFFER_CHUNK_SIZE = 8000;  // 8KB chunks to allow for non-contiguous memory

  HalDisplay& display;
  RenderMode renderMode;
  uint8_t textDarkness_ = 0;
  mutable bool absoluteGrayPlanes = false;
  Orientation orientation;
  uint8_t* frameBuffer = nullptr;
  uint32_t frameBufferLoans = 0;
  uint16_t panelWidth = HalDisplay::DISPLAY_WIDTH;
  uint16_t panelHeight = HalDisplay::DISPLAY_HEIGHT;
  uint16_t panelWidthBytes = HalDisplay::DISPLAY_WIDTH_BYTES;
  uint32_t frameBufferSize = HalDisplay::BUFFER_SIZE;
  std::vector<uint8_t*> bwBufferChunks;
  std::map<int, EpdFontFamily> fontMap;
  struct BitmapTextSize {
    int sourceId;
    int sourcePoints = 1;
    int points = 1;

    bool enlarged() const { return points > sourcePoints; }
    int scale(int value) const {
      if (!enlarged()) return value;
      return (value * points + (value >= 0 ? sourcePoints / 2 : -sourcePoints / 2)) / sourcePoints;
    }
  };
  static constexpr BitmapTextSize bitmapTextSize(int fontId) { return {fontId}; }
  void* bookFontContext_ = nullptr;
  int (*bookFontResolver_)(void*, uint32_t, uint8_t) = nullptr;
  uint32_t (*bookFontUsage_)(void*) = nullptr;
  uint32_t (*bookFontLoaded_)(void*) = nullptr;
  uint32_t (*bookFontSignature_)(void*, uint32_t) = nullptr;
  bool (*bookFontRestore_)(void*, uint32_t, uint32_t, uint32_t) = nullptr;
  // Shared bitmap row buffers. Every read/write must be inside BitmapScratchLock;
  // ensureBitmapScratchBuffers() asserts that contract before exposing them.
  mutable SemaphoreHandle_t bitmapScratchMutex_ = nullptr;
  mutable uint8_t* bitmapScratchOutputRow_ = nullptr;
  mutable size_t bitmapScratchOutputRowSize_ = 0;
  mutable uint8_t* bitmapScratchRowBytes_ = nullptr;
  mutable size_t bitmapScratchRowBytesSize_ = 0;

  // Tiled grayscale strip target. When active, drawPixel()/clearScreen()
  // operate on a caller-owned scratch holding one horizontal band of physical
  // rows [_stripY0, _stripY0 + _stripRows) instead of the shared framebuffer.
  mutable uint8_t* _stripBuf = nullptr;
  mutable int _stripY0 = 0;
  mutable int _stripRows = 0;
  mutable bool _stripActive = false;
#if ORBITINK_GFX_GRAY_PAIR
  // Gray-pair target: _stripBuf holds the LSB plane and grayPairMsb_ the MSB
  // plane. Only unscaled glyph bitmaps know both planes' output; any other
  // write or read taints the pass, and the caller re-renders per plane.
  mutable uint8_t* grayPairMsb_ = nullptr;
  mutable bool grayPairTainted_ = false;
#endif
  mutable bool toneText_ = true;  // smooth interface text, where the panel has 16 levels
  mutable uint32_t framesShown_ = 0;
  HalDisplay::RefreshMode (*refreshPolicy_)(void* ctx, HalDisplay::RefreshMode asked, bool progress) = nullptr;
  void* refreshPolicyCtx_ = nullptr;
  void (*frameHook_)() = nullptr;
  void frameLeaves() const {
    if (frameHook_) frameHook_();
  }
#if ORBITINK_UI_TONES
  mutable ToneLayer tones_;
  mutable uint32_t shownTones_ = 0;  // signature of the greys on the panel, 0 for none
  bool greysCanWait_ = false;        // see setGreysCanWait()
  ToneLayer::Area toneArea(int x, int y, int width, int height) const;
#endif
  void drawLevels(const uint8_t* levels, int width, int height, const glyphBitmap::Frame& frame, bool state) const;
  // The corners of a black rounded rectangle in 16 levels, `stroke` px thick or filled (0); false
  // without the greys: the caller then draws them in black and white. `corners`: cornerSet().
  bool drawSmoothCorners(int x, int y, int width, int height, int radius, int stroke, uint8_t corners) const;
  // A 16-grey cover: black and white dots in the framebuffer, its levels in the tones.
  bool drawGreyCover(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight, float cropX, float cropY) const;
  // Shows the framebuffer with the screen's greys; false when it has none or they cannot be
  // shown: the caller then sends the black and white frame.
  bool displayTones(HalDisplay::RefreshMode refreshMode, bool turnOffScreen) const;
  mutable uint64_t textCullGeneration_ = 0;
  mutable uint32_t textBoundsLookupFailures_ = 0;
  mutable int* textBounds_ = nullptr;  // two physical row bounds, owned by the line render

  // Optional logical-space clip used while a TextBlock is rendered inside a
  // table cell. Glyph bitmaps and background fills both pass through this
  // guard, so an emergency oversized codepoint cannot paint into a neighbour.
  mutable bool textClipActive_ = false;
  mutable int textClipLeft_ = 0;
  mutable int textClipTop_ = 0;
  mutable int textClipRight_ = 0;   // half-open
  mutable int textClipBottom_ = 0;  // half-open

  class BitmapScratchLock {
    const GfxRenderer& renderer_;
    bool locked_ = false;

   public:
    explicit BitmapScratchLock(const GfxRenderer& renderer);
    BitmapScratchLock(const BitmapScratchLock&) = delete;
    BitmapScratchLock& operator=(const BitmapScratchLock&) = delete;
    ~BitmapScratchLock();

    bool isLocked() const { return locked_; }
  };

  // Mutable because ensureSdCardFontReady() is const (called from layout code
  // that holds a const GfxRenderer&) but triggers SD card reads and heap
  // allocation inside the SdCardFont objects. Same pragmatic compromise as
  // fontCacheManager_ below.
  mutable std::map<int, SdCardFont*> sdCardFonts_;

  // Mutable because drawText() is const but needs to delegate scan-mode
  // recording to the (non-const) FontCacheManager. Same pragmatic compromise
  // as before, concentrated in a single pointer instead of four fields.
  mutable FontCacheManager* fontCacheManager_ = nullptr;

  void renderChar(const EpdFontFamily& fontFamily, uint32_t cp, int* x, int* y, bool pixelState,
                  EpdFontFamily::Style style) const;
  void freeBwBufferChunks();
  void freeBitmapScratchBuffers();
  bool ensureBitmapScratchBuffers(size_t outputRowSize, size_t rowBytesSize) const;
  bool bitmapScratchLockHeldByCurrentTask() const;
  void drawLegacyIcon(const uint8_t bitmap[], int x, int y, int width, int height, bool black) const;
  template <Color color>
  void drawPixelDither(int x, int y) const;
  template <Color color>
  void fillArc(int maxRadius, int cx, int cy, int xDir, int yDir) const;
  // Byte-aligned, orientation-specialized rectangle fill. Rotates the rect's
  // two opposing corners into physical-framebuffer space once, then walks each
  // physical row with head-mask / middle memset / tail-mask byte writes — no
  // per-pixel rotation, no per-pixel RMW.
  template <Color color>
  void fillRectImpl(int x, int y, int width, int height) const;

 public:
  explicit GfxRenderer(HalDisplay& halDisplay)
      : display(halDisplay), renderMode(BW), orientation(Portrait), bitmapScratchMutex_(xSemaphoreCreateMutex()) {
    assert(bitmapScratchMutex_ != nullptr && "Failed to create GfxRenderer bitmap scratch mutex");
  }
  GfxRenderer(const GfxRenderer&) = delete;
  GfxRenderer& operator=(const GfxRenderer&) = delete;
  GfxRenderer(GfxRenderer&&) = delete;
  GfxRenderer& operator=(GfxRenderer&&) = delete;
  ~GfxRenderer() {
    freeBwBufferChunks();
    freeBitmapScratchBuffers();
  }

  static constexpr int VIEWABLE_MARGIN_TOP = ScreenInsets{}.edges[0];
  static constexpr int VIEWABLE_MARGIN_RIGHT = ScreenInsets{}.edges[1];
  static constexpr int VIEWABLE_MARGIN_BOTTOM = ScreenInsets{}.edges[2];
  static constexpr int VIEWABLE_MARGIN_LEFT = ScreenInsets{}.edges[3];

  // Setup
  void begin();  // must be called right after display.begin()
  void insertFont(int fontId, EpdFontFamily font);
  // Clears both the flash-font map and any SD-font registration for fontId.
  // Coupled to avoid dangling SdCardFont* in sdCardFonts_ when callers free
  // the underlying SdCardFont and forget the SD-side unregister.
  void removeFont(int fontId);
  void setFontCacheManager(FontCacheManager* m) { fontCacheManager_ = m; }
  FontCacheManager* getFontCacheManager() const { return fontCacheManager_; }
  bool isFontCacheScanning() const;
  const std::map<int, EpdFontFamily>& getFontMap() const { return fontMap; }
  void registerSdCardFont(int fontId, SdCardFont* font) {
    ruledFontCached_ = false;
    sdCardFonts_[fontId] = font;
  }
  void unregisterSdCardFont(int fontId) { removeFont(fontId); }
  void clearSdCardFonts() {
    ruledFontCached_ = false;
    sdCardFonts_.clear();
  }
  const std::map<int, SdCardFont*>& getSdCardFonts() const { return sdCardFonts_; }
  bool isSdCardFont(int fontId) const { return sdCardFonts_.count(bitmapTextSize(fontId).sourceId) > 0; }
  // Ensure SD card font glyph data is loaded for the given text. Called from layout code
  // (which holds a const GfxRenderer&) before measuring word widths. Safe to call on non-SD fonts (no-op).
  // styleMask: bitmask of styles to prepare (bit 0=regular, 1=bold, 2=italic, 3=bold-italic).
  void ensureSdCardFontReady(int fontId, const char* utf8Text, uint8_t styleMask = 0x0F) const;
  void ensureSdCardFontReady(int fontId, const std::deque<std::string>& words, bool includeHyphen,
                             uint8_t styleMask = 0x0F) const;
  void ensureSdCardFontReady(int fontId, const uint32_t* codepoints, uint32_t cpCount, bool includeSpace,
                             bool includeHyphen, uint8_t styleMask = 0x0F) const;
  // Adds shaped RTL presentation forms to one bounded style bucket. The caller
  // owns the reusable scratch strings so clipping can batch pages without a
  // temporary heap allocation for every word.
  bool collectSdCardFontShapedRtlCodepoints(const char* utf8Text, uint32_t* codepoints, uint16_t& cpCount,
                                            uint16_t capacity, std::string& tokenScratch,
                                            std::string& visualScratch) const;
  bool releaseSdCardFontForLowMemory(int fontId, bool preserveAdvanceTable = false) const;

  // Orientation control (affects logical width/height and coordinate transforms)
  void setOrientation(const Orientation o) {
    orientation = o;
    updateViewport();
  }
  Orientation getOrientation() const { return orientation; }

  // Fading fix control

  // Screen ops
  int getScreenWidth() const;
  int getScreenHeight() const;
  void tapToLogical(float nx, float ny, int& outX, int& outY) const;
  void displayBuffer(HalDisplay::RefreshMode refreshMode = HalDisplay::FAST_REFRESH, bool turnOffScreen = false) const;
  // Lets the app choose the refresh of each displayBuffer() above from the one asked for, and turn
  // a displayProgressFrame() (`progress`) into a complete refresh.
  using RefreshPolicy = HalDisplay::RefreshMode (*)(void* ctx, HalDisplay::RefreshMode asked, bool progress);
  void setRefreshPolicy(RefreshPolicy policy, void* ctx) {
    refreshPolicy_ = policy;
    refreshPolicyCtx_ = ctx;
  }
  // Called each time a finished frame goes to the panel, before the wait for it.
  void setFrameHook(void (*hook)()) { frameHook_ = hook; }
  // With `wait`, a small change of an interface screen goes to the panel in black and white, and
  // the caller redraws its greys once the reader stops (HalDisplay::settleGreys()).
  void setGreysCanWait([[maybe_unused]] const bool wait) {
#if ORBITINK_UI_TONES
    if (greysCanWait_ != wait) shownTones_ = 0;
    greysCanWait_ = wait;
#endif
  }
  // Changes with each displayBuffer(): the same number means that nobody drew a screen meanwhile.
  uint32_t framesShown() const { return framesShown_; }
  // idleWork: as for displayGrayBuffer() below.
  bool displayBuffer(HalDisplay::RefreshMode refreshMode, void (*idleWork)(void* ctx), void* ctx) const;
  // See HalDisplay::displayProgressFrame().
  void displayProgressFrame() const;
  // See HalDisplay::refreshBesideGrays(); the rectangle is in screen coordinates.
  bool canRefreshBesideGrays() const;
  bool refreshBesideGrays(int x, int y, int width, int height) const;
  // Non-blocking refresh: starts the waveform and returns so CPU work (e.g.
  // grayscale strip rendering) can overlap the panel's refresh time. The
  // framebuffer must stay untouched until waitRefreshComplete(). Falls back to
  // a blocking refresh when the panel lacks deferral support. See HalDisplay::displayBufferAsync for the baseline
  // contract.
  void displayBufferAsync(HalDisplay::RefreshMode refreshMode = HalDisplay::FAST_REFRESH) const;
  void waitRefreshComplete() const;
  // True when displayBufferAsync() genuinely overlaps (the panel defers). Callers can skip overlap
  // scaffolding (e.g. whole-plane grayscale buffers) when false.
  bool supportsAsyncRefresh() const;
  bool supportsAsyncGrayscaleBase() const;
  bool supportsDeferredGrayscaleBase() const;
  bool displayGrayscaleBaseAsync(HalDisplay::RefreshMode fallback) const;
  void copyGrayscalePlanes(const uint8_t* lsb, const uint8_t* msb) const;
  // EXPERIMENTAL: Windowed update - display only a rectangular region
  // void displayWindow(int x, int y, int width, int height) const;
  void invertScreen() const;
  void invertRect(int x, int y, int width, int height) const;
  void clearScreen(uint8_t color = 0xFF) const;
  void getOrientedViewableTRBL(int* outTop, int* outRight, int* outBottom, int* outLeft) const;
  // Insets that layout must respect, inside the logical viewport.
  const ScreenInsets& getViewableInsets() const { return viewableInsets; }
  // The saved calibration itself (what the calibration screen edits).
  const ScreenInsets& getCalibrationInsets() const { return calibrationInsets; }
  void setViewableInsets(const ScreenInsets& insets) {
    if (!insets.valid()) return;
    calibrationInsets = insets;
    updateViewport();
  }
  // Insets every screen is designed for (HalScreenCalibration::defaults()).
  void setDesignInsets(const ScreenInsets& insets) {
    if (!insets.valid()) return;
    designInsets = insets;
    updateViewport();
  }
  // Full panel: no viewport, layout sees the calibration itself.
  void setFullPanel(bool on) {
    fullPanel_ = on;
    updateViewport();
  }
  bool isFullPanel() const { return fullPanel_; }
  // Physical-frame offset of logical (0, 0), for code that writes pixels itself.
  int getViewportX() const { return viewportX_; }
  int getViewportY() const { return viewportY_; }

  void beginStripTarget(uint8_t* scratch, int stripY0, int stripRows) const;
  void endStripTarget() const;
#if ORBITINK_GFX_GRAY_PAIR
  // Render both gray planes in one traversal: call with render mode
  // GRAYSCALE_LSB, draw, then endGrayPairTarget(). It returns true when both
  // planes are exactly what separate LSB and MSB passes would have produced;
  // false means something other than an unscaled glyph touched the target
  // (shapes, scaled glyphs, images, pixel reads) and the planes must be
  // re-rendered one at a time.
  void beginGrayPairTarget(uint8_t* lsb, uint8_t* msb, int rows) const;
  bool endGrayPairTarget() const;
#endif
  bool glyphIntersectsStrip(int x0, int y0, int x1, int y1) const;
  // One immutable page replay, under the renderer's RenderLock. Bounds must not
  // survive font/layout changes or the next page turn. No heap allocation.
  class TextCullingScope {
    const GfxRenderer& renderer_;

   public:
    explicit TextCullingScope(const GfxRenderer& renderer, bool enabled = true);
    ~TextCullingScope();
    TextCullingScope(const TextCullingScope&) = delete;
    TextCullingScope& operator=(const TextCullingScope&) = delete;
  };
  uint64_t textCullGeneration() const { return _stripActive ? textCullGeneration_ : 0; }
  void beginTextBounds(int* bounds) const;
  void endTextBounds() const;
  void recordTextBounds(int x0, int y0, int x1, int y1) const;
  bool isStripTargetActive() const { return _stripActive; }
  bool isTextClipActive() const { return textClipActive_; }
  uint8_t* getWriteTarget() const {
    markGrayPairTainted();
    return _stripActive ? _stripBuf : frameBuffer;
  }
  void markGrayPairTainted() const {
#if ORBITINK_GFX_GRAY_PAIR
    if (grayPairMsb_) grayPairTainted_ = true;
#endif
  }
  int getWriteOriginY() const { return _stripActive ? _stripY0 : 0; }
  int getWriteRows() const { return _stripActive ? _stripRows : panelHeight; }

  // Drawing
  bool isPixelBlack(int x, int y) const;
  bool hasBlackPixels(int x, int y, int width, int height) const;
  void drawPixel(int x, int y, bool state = true) const;
  // Unscaled glyphs share one clipped, orientation-aware rasterizer.
  // A glyph of an interface face with 16-level contours: thresholded into the framebuffer, its
  // contours into the tones. False when the face has none.
  bool drawContourGlyph(const EpdFontData* fontData, const EpdGlyph* glyph, const glyphBitmap::Frame& frame,
                        bool state) const;
  // The same for a drawing in 16 levels, 4 bits per pixel on whole-byte rows (0 paper, 15 ink).
  void drawIconLevels(const uint8_t* levels, int x, int y, int width, int height, bool state) const;
  // Set in an icon's opticalCenterY: its levels follow its 1-bit rows (generate_icons.py --levels).
  static constexpr int kLevelIcon = 0x4000;
  void drawGlyphBitmap(const uint8_t* bitmap, int width, int height, const glyphBitmap::Frame& frame, bool twoBit,
                       RenderMode mode, bool state) const;
  void drawLine(int x1, int y1, int x2, int y2, bool state = true) const;
  void drawLine(int x1, int y1, int x2, int y2, int lineWidth, bool state) const;
  void drawArc(int maxRadius, int cx, int cy, int xDir, int yDir, int lineWidth, bool state) const;
  void drawRect(int x, int y, int width, int height, bool state = true) const;
  void drawRect(int x, int y, int width, int height, int lineWidth, bool state) const;
  void drawRoundedRect(int x, int y, int width, int height, int lineWidth, int cornerRadius, bool state) const;
  void drawRoundedRect(int x, int y, int width, int height, int lineWidth, int cornerRadius, bool roundTopLeft,
                       bool roundTopRight, bool roundBottomLeft, bool roundBottomRight, bool state) const;
  void maskRoundedRectOutsideCorners(int x, int y, int width, int height, int radius, Color color = Color::White) const;
  void fillRect(int x, int y, int width, int height, bool state = true) const;
  void fillRectDither(int x, int y, int width, int height, Color color) const;
  // Greys of an interface screen on a panel with 16 levels (ORBITINK_UI_TONES); nothing
  // elsewhere, where the black and white frame is the whole screen. Levels go from 0 (white)
  // to 15 (black); a surface's are in sixteenths of a level (ToneLayer::kFull each).
  // Paper: the area's white pixels, under what is drawn before or after. clearScreen() forgets it.
  void toneSurface(int x, int y, int width, int height, int level, int radius = 0) const;
  void toneSurface(int x, int y, int width, int height, ToneLayer::Fade fade, int radius = 0) const;
  // Paper made darker by `opacity` / 255 of black: a shadow.
  void toneShade(int x, int y, int width, int height, int opacity) const;
  // The tone of a rule, for the lists that ask for one through fillRectDither().
  static constexpr int kRuleTone = 4;
  // Ink: the area's black pixels.
  void toneInk(int x, int y, int width, int height, int level) const;
  // The framebuffer holds the MSB plane of an antialiased text: puts `screen` back, with that
  // text's two greys as smooth text.
  void toneGrays(const uint8_t* screen, const uint8_t* lsb) const;
  // Plain interface text while it lives: a page the reader sends in black and white with its
  // own antialiasing pass.
  class PlainText {
   public:
    explicit PlainText(const GfxRenderer& renderer) : renderer(renderer), before(renderer.toneText_) {
      renderer.toneText_ = false;
    }
    ~PlainText() { renderer.toneText_ = before; }
    PlainText(const PlainText&) = delete;
    PlainText& operator=(const PlainText&) = delete;

   private:
    const GfxRenderer& renderer;
    const bool before;
  };
  // The greys and smooth text of an area about to be drawn over for a moment, and back: goes with
  // copyRegionToBuffer() and copyBufferToRegion(). Nothing else is drawn in between.
  ToneLayer::Patch saveTones(int x, int y, int width, int height) const;
  void restoreTones(ToneLayer::Patch& patch) const;
  // White paper and black ink again. fillRect() and fillRoundedRect() do it themselves: a box
  // painted over a grey area hides it.
  void toneReset(int x, int y, int width, int height, int radius = 0) const;
  // The 16-level picture last drawn inside an area (a cover), and the same drawn again where it
  // was: for the caches that keep a cover's framebuffer pixels. Null without greys.
  ToneLayer::ImageRef toneImage(int x, int y, int width, int height) const;
  void restoreToneImage(const ToneLayer::ImageRef& picture) const;
  // Light grey under what is already drawn: sets the LightGray pattern's black pixels and
  // leaves every other pixel as it is, so text and icons drawn before stay whole.
  void shadeRect(int x, int y, int width, int height) const;
  void fillRoundedRect(int x, int y, int width, int height, int cornerRadius, Color color) const;
  void fillRoundedRect(int x, int y, int width, int height, int cornerRadius, bool roundTopLeft, bool roundTopRight,
                       bool roundBottomLeft, bool roundBottomRight, Color color) const;
  void drawImage(const uint8_t bitmap[], int x, int y, int width, int height) const;
  void drawImageInverted(const uint8_t bitmap[], int x, int y, int width, int height) const;
  void drawIcon(const uint8_t bitmap[], int x, int y, int size) const;
  void drawIcon(const uint8_t bitmap[], int x, int y, int width, int height) const;
  void drawIconInverted(const uint8_t bitmap[], int x, int y, int size) const;
  void drawIconInverted(const uint8_t bitmap[], int x, int y, int width, int height) const;
  // monochromeMask draws nonwhite pixels as black without changing the active
  // grayscale session; white pixels remain transparent.
  bool drawBitmap(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight, float cropX = 0, float cropY = 0,
                  bool monochromeMask = false) const;
  bool drawBitmap1Bit(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight) const;
  // Counter-invert content images in the logical framebuffer so output-level
  // Dark Mode leaves their original polarity unchanged.
  void preserveImagePolarity(int x, int y, int width, int height) const;
  bool isDisplayInverted() const { return display.isInverted(); }
  enum class RefreshContent { Ui, Text, TwoToneText, Image };
  void setReaderRefresh(RefreshContent content) const;
  bool supportsTextGrayscale() const;
  bool combinesGrayscaleBase() const;
  bool displayRetainedGrayscaleOverlay(int x, int y, int width, int height, bool restore = false) const;
  // Trapezoidal blit used by Flow/iPod-style carousels. Fits the bitmap into a
  // bounding box of width `w` and height `max(hL, hR)` whose top-left is (x, y).
  void drawPerspectiveBitmap(const Bitmap& bitmap, int x, int y, int w, int hL, int hR) const;
  void fillPolygon(const int* xPoints, const int* yPoints, int numPoints, bool state = true) const;
  // Snapshot / restore a screen-coordinate framebuffer region. The renderer
  // byte-aligns the panel-memory rectangle internally, so callers must pass the
  // same rectangle to restore the saved pixels.
  size_t readFramebufferRegion(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t* dst, size_t dstCapacity) const;
  void writeFramebufferRegion(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t* src);

  // Text
  struct TextVerticalBounds {
    int top = 0;
    int bottom = 0;
    void include(int y, int height) {
      if (height <= 0) return;
      if (top == bottom) {
        top = y;
        bottom = y + height;
      } else {
        if (y < top) top = y;
        if (y + height > bottom) bottom = y + height;
      }
    }
  };

 private:
  // One entry for the last regular face. Font registration changes run with readers quiesced.
  mutable std::mutex ruledFontMutex_;
  mutable bool ruledFontCached_ = false;
  struct LetterInk {
    uint8_t encodedTop = 0;  // Zero is empty, 1..255 encodes -127..127.
    uint8_t height = 0;
  };
  mutable std::array<LetterInk, 95> latinLetters_{};
  void selectRuledFont(int fontId) const;
  mutable bool latinBodyValid_ = false;
  mutable int ruledFontId_ = 0;
  mutable TextVerticalBounds latinBody_{}, latinExtent_{};
  void drawOrMeasureText(int fontId, int x, int y, const char* text, bool black, EpdFontFamily::Style style,
                         BidiUtils::BidiBaseDir baseDir, int8_t spacing, TextVerticalBounds* bounds,
                         LetterInk* letters = nullptr) const;

 public:
  // Regular ascender-to-baseline band and ordinary ink extents, relative to the text origin.
  bool getLatinBodyBounds(int fontId, TextVerticalBounds& body, TextVerticalBounds& extent) const;
  // Visible glyph bounds relative to the y coordinate passed to drawText().
  TextVerticalBounds getTextVerticalBounds(int fontId, const char* text,
                                           EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                                           BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO,
                                           int8_t spacing = 0) const;
  int getTextWidth(int fontId, const char* text, EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                   BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO, int8_t characterSpacing = 0) const;
  void drawCenteredText(int fontId, int y, const char* text, bool black = true,
                        EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                        BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO) const;
  void drawText(int fontId, int x, int y, const char* text, bool black = true,
                EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO, int8_t characterSpacing = 0) const;
  // The name is FreeInkUI's hook for gray text (GfxRendererTarget::tryDrawTextDither looks
  // it up), not a description: nothing is dithered here.
  // Gray text for FreeInkUI foregrounds (a disabled row). The UI draws in the 1-bit
  // plane, where any dither pattern breaks 1-2 px glyph strokes, so gray text is drawn
  // as solid ink in the regular weight: lighter than the bold labels it sits among,
  // still fully legible. Black and White draw as drawText.
  void drawTextDither(int fontId, int x, int y, const char* text, Color color,
                      EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  // Guard text/background pixels while a table cell is rendered. The guard is
  // intentionally single-level and scoped by the caller; nested use is a
  // programming error caught in debug builds.
  void beginTextClip(int x, int y, int width, int height) const;
  void endTextClip() const;
  int getSpaceWidth(int fontId, EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  /// Returns the total inter-word advance: fp4::toPixel(spaceAdvance + kern(leftCp,' ') + kern(' ',rightCp)).
  /// Using a single snap avoids the +/-1 px rounding error that arises when space advance and kern are
  /// snapped separately and then added as integers.
  int getSpaceAdvance(int fontId, uint32_t leftCp, uint32_t rightCp, EpdFontFamily::Style style) const;
  /// Returns the kerning adjustment between two adjacent codepoints.
  int getKerning(int fontId, uint32_t leftCp, uint32_t rightCp, EpdFontFamily::Style style,
                 int8_t characterSpacing = 0) const;
  /// Returns the rendered advance of \p text. When \p followingCp is supplied,
  /// includes its kerning with the final glyph in the same fixed-point rounding
  /// step that drawText() uses, without drawing or consuming that codepoint.
  int getTextAdvanceX(int fontId, const char* text, EpdFontFamily::Style style, uint32_t followingCp = 0,
                      int8_t characterSpacing = 0) const;
  bool getCodepointMetrics(int fontId, uint32_t cp, EpdFontFamily::Style style, int32_t& advanceFP, int& top) const;
  // True when the font's own faces (the style or its regular face) draw this codepoint,
  // not a fallback font or the replacement glyph.
  bool hasOwnGlyph(int fontId, uint32_t cp, EpdFontFamily::Style style) const;
  int drawScaledCodepoint(int fontId, uint32_t cp, EpdFontFamily::Style style, int x, int baselineY, int scale256,
                          bool pixelState = true) const;
  int getFontAscenderSize(int fontId) const;
  int getLineHeight(int fontId) const;
  // Zero means the font has no reader point-size registration.
  uint8_t getFontPointSize(int fontId) const;
  int getFontIdForSize(int fontId, uint8_t points) const;
  void setBookFontResolver(void* context, int (*resolve)(void*, uint32_t, uint8_t), uint32_t (*usage)(void*) = nullptr,
                           uint32_t (*loaded)(void*) = nullptr, uint32_t (*signature)(void*, uint32_t) = nullptr,
                           bool (*restore)(void*, uint32_t, uint32_t, uint32_t) = nullptr) {
    bookFontContext_ = context;
    bookFontResolver_ = resolve;
    bookFontUsage_ = usage;
    bookFontLoaded_ = loaded;
    bookFontSignature_ = signature;
    bookFontRestore_ = restore;
  }
  uint32_t bookFontUsage() const { return bookFontUsage_ ? bookFontUsage_(bookFontContext_) : 0; }
  uint32_t bookFontLoaded() const { return bookFontLoaded_ ? bookFontLoaded_(bookFontContext_) : 0; }
  uint32_t bookFontSignature(uint32_t mask) const {
    return bookFontSignature_ ? bookFontSignature_(bookFontContext_, mask) : 0;
  }
  bool restoreBookFonts(uint32_t mask, uint32_t loaded, uint32_t signature) const {
    return bookFontRestore_ ? bookFontRestore_(bookFontContext_, mask, loaded, signature)
                            : mask == 0 && loaded == 0 && signature == 0;
  }
  int resolveBookFont(int readerFontId, uint32_t family, uint8_t points = 0) const {
    if (!points) points = getFontPointSize(readerFontId);
    const int id = family && bookFontResolver_ ? bookFontResolver_(bookFontContext_, family, points) : 0;
    return id ? id : getFontIdForSize(readerFontId, points);
  }
  std::string truncatedText(int fontId, const char* text, int maxWidth,
                            EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  /// Word-wrap \p text into at most \p maxLines lines, each no wider than
  /// \p maxWidth pixels. Overflowing words and excess lines are UTF-8-safely
  /// truncated with an ellipsis (U+2026).
  std::vector<std::string> wrappedText(int fontId, const char* text, int maxWidth, int maxLines,
                                       EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;

  // Helper for drawing rotated text (90 degrees clockwise, for side buttons)
  void drawTextRotated90CW(int fontId, int x, int y, const char* text, bool black = true,
                           EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  int getTextHeight(int fontId) const;

  // Grayscale functions
  void setRenderMode(RenderMode mode);
  bool grayPlanesAreAbsolute() const { return absoluteGrayPlanes; }
  bool supportsAbsoluteGrayscale() const;
  bool displayAbsoluteGrayscaleBase(HalDisplay::RefreshMode fallback = HalDisplay::HALF_REFRESH) const;
  // Direct grayscale folds the B/W base into the grayscale pass
  // (GrayscaleBase::Combined) instead of pushing a separate base refresh first.
  // It encodes complete planes just like Absolute, and every panel driver that
  // reports Direct also reports Absolute, so Direct is only ever an upgrade.
  // The GrayscaleMode enum stays out of this header: the simulator's HalDisplay
  // does not define it.
  bool supportsDirectGrayscale() const;
  bool displayDirectGrayscaleBase(HalDisplay::RefreshMode fallback = HalDisplay::HALF_REFRESH) const;
  RenderMode getRenderMode() const { return renderMode; }
  uint8_t getTextDarkness() const { return textDarkness_; }

  // Scope reader-only drawing, including all grayscale replays. Restores on
  // every return path so menus and other activities keep their normal text.
  class TextDarknessScope {
   public:
    TextDarknessScope(GfxRenderer& renderer, uint8_t level) : renderer_(renderer), previous_(renderer.textDarkness_) {
      renderer_.textDarkness_ = level <= 2 ? level : 0;
    }
    ~TextDarknessScope() { renderer_.textDarkness_ = previous_; }
    TextDarknessScope(const TextDarknessScope&) = delete;
    TextDarknessScope& operator=(const TextDarknessScope&) = delete;

   private:
    GfxRenderer& renderer_;
    uint8_t previous_;
  };
  // Grayscale preconditioning settle pass (no-op on X4). The rect overload
  // takes the gray region in LOGICAL screen coordinates and rotates it to the
  // panel; the no-arg overload settles the full frame. Call after the BW base
  // frame is displayed and before the grayscale planes are written.
  void preconditionGrayscale() const;
  void preconditionGrayscale(int x, int y, int w, int h) const;
  // Display the framebuffer as the base frame for a grayscale overlay that
  // follows (X3: OEM differential base waveform; others: plain display with
  // `fallback`).
  void displayGrayscaleBase(HalDisplay::RefreshMode fallback = HalDisplay::HALF_REFRESH,
                            bool turnOffScreen = false) const;
  void copyGrayscaleLsbBuffers() const;
  void copyGrayscaleMsbBuffers() const;
  void displayGrayBuffer(bool turnOffScreen = false) const;
  // idleWork: see HalDisplay::displayGrayBuffer(). The simulator has no waveform
  // and runs it right after the refresh. Returns whether it ran.
  bool displayGrayBuffer(void (*idleWork)(void* ctx), void* ctx) const;
#ifdef SIMULATOR
  // Smoke checks: copies of the LSB [0] and MSB [1] gray planes last sent to the panel.
  mutable std::vector<uint8_t> simulatorSentGrayPlanes[2];
#endif
  void writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t* scratch, int yStart, int numRows) const;
  bool shouldSkipImageBlanking() const;
  bool cleanRefreshCoversImages() const;
  bool supportsStripGrayscale() const;
  bool storeBwBuffer();    // Returns true if buffer was stored successfully
  void restoreBwBuffer();  // Restore and free the stored buffer
  void cleanupGrayscaleWithFrameBuffer() const;

  // Font helpers
  const uint8_t* getGlyphBitmap(const EpdFontData* fontData, const EpdGlyph* glyph) const;

  // Lend the 48 KB framebuffer's bytes to a memory-hungry phase (chapter
  // builds) WITHOUT freeing the allocation, so it never moves and repeated
  // loans cannot fragment the heap. Between release and restore NOTHING may
  // draw or display — the panel keeps showing its last refreshed image. The
  // lent bytes are published via buildscratch::claim() for consumers like
  // InflateStream. restore returns the buffer white, so the caller must
  // redraw the full screen; it cannot fail (no allocation involved).
  void releaseFrameBufferForBuild();
  bool restoreFrameBufferAfterBuild();
  bool hasFrameBuffer() const { return frameBuffer != nullptr; }
  // RenderLock protects the counter. Every loan returns blank storage, so
  // incremental callers compare it to detect destruction of the visible page.
  uint32_t frameBufferLoanCount() const { return frameBufferLoans; }

  // RAII form of the loan above, for blocking build regions with early-return
  // error paths: restores on scope exit (or explicitly via end()). Display the
  // popup/screen the panel should hold BEFORE constructing one. Constructing
  // while the framebuffer is already lent yields an inert loan (nesting-safe).
  class FrameBufferLoan {
   public:
    explicit FrameBufferLoan(GfxRenderer& renderer);
    ~FrameBufferLoan() { end(); }
    void end();
    FrameBufferLoan(const FrameBufferLoan&) = delete;
    FrameBufferLoan& operator=(const FrameBufferLoan&) = delete;

   private:
    GfxRenderer& renderer_;
    bool active_ = false;
  };

  // Low level functions
  uint8_t* getFrameBuffer() const;
  size_t getBufferSize() const;
  uint16_t getDisplayWidth() const { return panelWidth; }
  uint16_t getDisplayHeight() const { return panelHeight; }
  uint16_t getDisplayWidthBytes() const { return panelWidthBytes; }

  // Region cache: take a logical (orientation-aware) rect, hit the framebuffer
  // bytes that the rect can have touched, and pump them in or out of a caller-
  // supplied buffer. Used by HomeActivity to snapshot just the cover tile
  // (~16 KB in Portrait) instead of cloning the entire 48 KB framebuffer.
  //
  // getRegionByteSize: required buffer length for the rect at current orientation.
  // copyRegionToBuffer / copyBufferToRegion: false if `bufSize` is smaller than that.
  size_t getRegionByteSize(int logicalX, int logicalY, int logicalW, int logicalH) const;
  bool copyRegionToBuffer(int logicalX, int logicalY, int logicalW, int logicalH, uint8_t* buf, size_t bufSize) const;
  // Preserve neighbors sharing the first or last byte when restoring cached tiles.
  enum class RegionEdges { Overwrite, Preserve };
  bool copyBufferToRegion(int logicalX, int logicalY, int logicalW, int logicalH, const uint8_t* buf, size_t bufSize,
                          RegionEdges edges = RegionEdges::Overwrite) const;
};
