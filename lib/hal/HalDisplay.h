#pragma once
#include <Arduino.h>
#include <EInkDisplay.h>
#ifndef SIMULATOR
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#endif

class HalDisplay {
 public:
  using GrayscaleMode = freeink::GrayscaleMode;
  using GrayscaleCapabilities = freeink::GrayscaleCapabilities;
  using GrayscaleBase = freeink::GrayscaleBase;
  GrayscaleCapabilities grayscaleCapabilities(GrayscaleMode mode = GrayscaleMode::Overlay) const;
  // Constructor with pin configuration
  HalDisplay();

  // Destructor
  ~HalDisplay();

  // Refresh modes
  enum RefreshMode {
    FULL_REFRESH,  // Full refresh with complete waveform
    HALF_REFRESH,  // Half refresh (1720ms) - balanced quality and speed
    FAST_REFRESH   // Fast refresh using custom LUT
  };

  bool displayGrayscaleBase(GrayscaleMode mode, RefreshMode fallback, bool turnOffScreen = false);

  // Pass seamless=true on any path where the panel already shows the
  // content it should after begin() returns (silent reboot's popup,
  // sleep-wake with a restored buffer). Skips the wakeup-gated
  // requestResync() and defuses the SDK's X3 _x3InitialFullSyncsRemaining
  // counter; otherwise the first two paints get promoted to FULL
  // (~770ms each on X3).
  void begin(bool seamless = false);
  // Starts hardware initialization on SDMMC S3 boards; begin() joins it before
  // applying wake policy. SPI boards keep their existing synchronous path.
  void startBegin();

  // Selected SDK driver identity; nullptr before display initialization.
  const char* getControllerName() const;
  const char* getPanelName() const;

  // Display dimensions
  static constexpr uint16_t DISPLAY_WIDTH = EInkDisplay::DISPLAY_WIDTH;
  static constexpr uint16_t DISPLAY_HEIGHT = EInkDisplay::DISPLAY_HEIGHT;
  static constexpr uint16_t DISPLAY_WIDTH_BYTES = DISPLAY_WIDTH / 8;
  static constexpr uint32_t BUFFER_SIZE = DISPLAY_WIDTH_BYTES * DISPLAY_HEIGHT;

  // Frame buffer operations
  void clearScreen(uint8_t color = 0xFF) const;
  void drawImage(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                 bool fromProgmem = false) const;
  void drawImageTransparent(const uint8_t* imageData, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                            bool fromProgmem = false) const;

  void displayBuffer(RefreshMode mode = RefreshMode::FAST_REFRESH, bool turnOffScreen = false);
  // Shows a 16-level image (4 bits per pixel, 0 white to 15 black, high nibble = left pixel)
  // instead of the framebuffer. False when the panel takes none or the refresh failed.
  bool displayGray16Image(const uint8_t* levels, RefreshMode mode, bool turnOffScreen = false);
  // Draws the greys that a small change of a 16-level image showed as black or white. Nothing to
  // do, and false, when the panel shows them already. With `mayClean`, a complete refresh instead
  // once 15 fast ones went by, whatever they showed.
  bool settleGreys(bool mayClean);
  // Frames that did not reach the panel. The 4 Plus keeps the last one for settleGreys(); the
  // other panels report none.
  struct Health {
    bool ready = true;          // false: the display has no memory and shows nothing
    uint32_t failedFrames = 0;  // in a row
    uint32_t totalFailed = 0;   // since the start
    int lastError = 0;          // the driver's code
  };
  Health health() const;
#if ORBITINK_HW_TEST
  // The pushes that draw each grey from white (FreeInkDisplay::setGray16Levels), nullptr for the usual ones.
  bool setGray16Levels(const uint8_t (*paths)[3]) { return einkDisplay.setGray16Levels(paths); }
#endif
  // A frame is about to be composed: the panel's supply comes up meanwhile, where that takes time.
  void prepareRefresh();
  // Same refresh, with idleWork as in displayGrayBuffer() below.
  bool displayBuffer(RefreshMode mode, void (*idleWork)(void* ctx), void* ctx);
  // A frame of a progress screen whose other content does not change. On the EEGO A4
  // it goes out as a window paint, which holds unchanged black instead of re-driving
  // it: dozens of full fast refreshes left the screen's black title printed on the
  // panel. Elsewhere it is a fast refresh.
  void displayProgressFrame();
  // While the panel shows an anti-aliased page, one light refresh of a rectangle (panel
  // coordinates) from the framebuffer; the greys outside it stay. False: nothing was sent.
  bool canRefreshBesideGrays() const;
  bool refreshBesideGrays(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  // Persistently invert panel output while leaving framebuffer drawing in its
  // normal logical colors.
  void setInverted(bool inverted);
  // Called under RenderLock around book-page presentation, including its AA pass.
  void setReaderRefresh(bool reading);
  void setOverlayFullTone(bool fullTone);
  bool displayRetainedGrayscaleOverlay(uint16_t x, uint16_t y, uint16_t width, uint16_t height, bool restore);
  // Restore the controller's old-image plane from the saved Quick Resume frame.
  // Returns false when the SDK or panel cannot support a differential first paint.
  bool restoreVisibleFrame();
  // Non-blocking refresh (shadow-free): starts the panel waveform and returns
  // while the panel refreshes on its own. The framebuffer must stay untouched
  // until waitRefreshComplete(), and the caller must rebuild the differential
  // baseline before the next differential update (the tiled grayscale cleanup
  // does). Panels without deferral fall back to a blocking refresh.
  void displayBufferAsync(RefreshMode mode = RefreshMode::FAST_REFRESH);
  // Block until a pending deferred refresh completes (no-op when none is).
  void waitRefreshComplete();
  // True when displayBufferAsync() genuinely overlaps (panel driver defers);
  // false where it falls back to a blocking refresh.
  bool supportsAsyncRefresh() const;
  // True when the normal async refresh is equivalent to the panel's grayscale
  // base pass. X3 has a dedicated grayscale waveform and must stay blocking.
  bool supportsAsyncGrayscaleBase() const;
  bool supportsDeferredGrayscaleBase() const;
  bool displayGrayscaleBaseAsync(RefreshMode fallback);
  void refreshDisplay(RefreshMode mode = RefreshMode::FAST_REFRESH, bool turnOffScreen = false);
  bool isInverted() const;

  // Power management
  void deepSleep();
  // How light the panel's four image gray levels look (black, dark, light, white; 0-255).
  void imageGrayLevels(uint8_t levels[4]) const;
  // EEGO A4 only: true while the SDK's VCOM history (freeink-sdk 8e9bf29) holds fewer
  // than three valid readings and this device has not yet spent its measurement budget.
  // Until then the panel runs on the stock VCOM 0x32, which leaves some panels fuzzy.
  bool vcomCalibrationDue() const;
  // Measures VCOM_DC once (about 9.3 s) and records it. Disturbs the image on the glass:
  // the caller holds RenderLock and repaints the whole screen afterwards.
  void calibrateVcom();
#if !defined(SIMULATOR) && FREEINK_DEVICE_EEGO_A4
  // The SDK's saved VCOM history as the panel uses it: readings (0-3), the newest one, the
  // value in force (median of three, 0 while fewer exist) and OrbitInk's attempt count.
  struct VcomRecord {
    uint8_t readings = 0;
    uint8_t newest = 0;
    uint8_t inUse = 0;
    uint8_t attempts = 0;
  };
  VcomRecord vcomRecord() const;
  // Diagnostics' manual calibration: three fresh readings (about 30 s) saved together.
  // Returns the median now in force, or 0 when a reading failed (the previous history
  // stays). Disturbs the glass: the caller holds RenderLock and repaints in full.
  uint8_t calibrateVcomNow();
  // Diagnostics' "back to factory VCOM": forgets every saved reading and the attempt count.
  // The panel runs on the SDK's stock value (0x32) from its next start, then the sleep-time
  // measurement takes three readings again. False when NVS refused a write.
  bool resetVcomToFactory();
#endif
  // Caller holds RenderLock; parks the controller without changing device sleep or frontlight.
  void controllerIdle();

  // Access to frame buffer
  uint8_t* getFrameBuffer() const;

  // Lend the framebuffer's ~48 KB STORAGE to a memory-hungry phase (chapter
  // builds) without freeing it: the allocation never moves, so repeated loans
  // cannot fragment the heap (free+realloc measurably did). No display calls
  // between lend and return; the panel keeps its last refreshed image. The
  // buffer comes back white — redraw fully. Returns nullptr if already lent.
  uint8_t* lendFrameBufferStorage(uint32_t* sizeOut);
  void returnFrameBufferStorage();

  // X3 grayscale preconditioning (OEM "AA-pre-BW(mid)" settle pass), windowed
  // to the gray region in physical panel coordinates (no-arg = full frame).
  // Call after the BW base frame is displayed and before the grayscale planes
  // are written; no-op on X4. See EInkDisplay::preconditionGrayscale.
  void preconditionGrayscale();
  void preconditionGrayscale(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

  // Display the framebuffer as the base frame for a grayscale overlay that
  // follows. X3 uses the OEM differential base waveform ("AA-pre-BW(mid)");
  // other panels display normally with `fallback` mode (previous behavior).
  // Forces the same X3 resync that displayBuffer(HALF)/displayBuffer(FULL) do
  // whenever `fallback` isn't FAST_REFRESH, so a HALF/FULL caller gets a clean
  // base instead of ghosting through the differential waveform.
  void displayGrayscaleBase(RefreshMode fallback = HALF_REFRESH, bool turnOffScreen = false);

  void copyGrayscaleBuffers(const uint8_t* lsbBuffer, const uint8_t* msbBuffer);
  void copyGrayscaleLsbBuffers(const uint8_t* lsbBuffer);
  void copyGrayscaleMsbBuffers(const uint8_t* msbBuffer);
  void cleanupGrayscaleBuffers(const uint8_t* bwBuffer);

  void displayGrayBuffer(bool turnOffScreen = false);
  // Same refresh, and idleWork runs at most once while its waveform drives the
  // panel (FreeInkDisplay::setRefreshIdleHook). The Metalio E-Ink 4 Plus runs
  // it once the panel is done. Other drivers without that hook never run it; returns whether it
  // ran. idleWork must not touch the display or the frame buffer and runs with the caller's locks
  // held.
  bool displayGrayBuffer(bool turnOffScreen, void (*idleWork)(void* ctx), void* ctx);

  // Tiled grayscale: stream one band of a plane (lsbPlane selects LSB/MSB RAM)
  // straight to the controller; supportsStripGrayscale() gates the path. See
  // EInkDisplay::writeGrayscalePlaneStrip.
  void writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t* rows, uint16_t yStart, uint16_t numRows);
  // Firmware policy for the reader's extra white-image refresh.
  bool shouldSkipImageBlanking() const;
  // True when a HALF or FULL refresh flashes every pixel, changed or not, so that it
  // shows an image page cleanly with no blank refresh before it.
  bool cleanRefreshCoversImages() const;
  bool supportsStripGrayscale() const;

  // Runtime geometry passthrough
  uint16_t getDisplayWidth() const;
  uint16_t getDisplayHeight() const;
  uint16_t getDisplayWidthBytes() const;
  uint32_t getBufferSize() const;

 private:
  void beginHardware();
  bool hardwareReady = false;
#ifndef SIMULATOR
  StaticSemaphore_t beginDoneStorage{};
  SemaphoreHandle_t beginDone = nullptr;
#endif
  EInkDisplay einkDisplay;
};

extern HalDisplay display;
