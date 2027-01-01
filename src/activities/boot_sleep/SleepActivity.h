#pragma once
#include <cstdint>
#include <string>
#include <utility>

#include "activities/Activity.h"

class Bitmap;
struct Rect;

// The BookOrbit sleep sync draws the sleep screen twice: before the sync, and again once
// it is over, because the screen loses contrast while the sync runs behind it. The first
// pass records what the second needs to come out the same: the random image it picked,
// and the screen a Page Overlay was drawn over. The second pass has no popup.
enum class SleepScreenPass : uint8_t { Normal, RecordForRedraw, Redraw };

class SleepActivity final : public Activity {
 public:
  explicit SleepActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool canSnapshotOverlayBackground,
                         std::string currentBookPath = {}, bool fromTimeout = false,
                         GfxRenderer::Orientation sleepPopupOrientation = GfxRenderer::Orientation::Portrait,
                         SleepScreenPass pass = SleepScreenPass::Normal)
      : Activity("Sleep", renderer, mappedInput),
        canSnapshotOverlayBackground(canSnapshotOverlayBackground),
        currentBookPath(std::move(currentBookPath)),
        fromTimeout(fromTimeout),
        sleepPopupOrientation(sleepPopupOrientation),
        pass(pass) {}
  void onEnter() override;
  void showSleepPopup();
  // Whether this screen is independent of the outgoing activity's saves.
  bool rendersBeforeExit() const;
  bool hasMonochromeFrame() const { return monochromeFrame; }

 private:
  void renderSleepScreen();
  bool rendersQuickResume() const;
  void recordOverlayBackground() const;
  void recordRandomImage() const;
  void loadRedrawRecord();
#ifdef SIMULATOR
  friend struct UpstreamFeatureSmokeTest;
#endif
  void renderDefaultSleepScreen() const;
  void renderCustomSleepScreen() const;
  bool renderCustomSleepImage(const std::string& path) const;
  void renderCoverSleepScreen() const;
  void renderReadingStatsSleepScreen() const;
  void renderMinimalSleepScreen() const;
  void renderMinimalStatsSleepScreen() const;
  void renderDashboardSleepScreen() const;
  void renderAgendaSleepScreen() const;
  bool drawAgendaPicture(const std::string& path, const Rect& band) const;
  bool drawAgendaCover(const std::string& path, const Rect& cover) const;
  struct BitmapPlacement {
    int x, y, width, height;
    float cropX, cropY;
    bool framed;  // on the page, with its edge and "Asleep"
  };
  BitmapPlacement prepareSleepBitmap(Bitmap& bitmap) const;
  bool drawSleepBitmap(Bitmap& bitmap, const BitmapPlacement& placement) const;
  bool renderBitmapSleepScreen(Bitmap& bitmap) const;
  // The book cover fitted to the screen: framed on the page over "Asleep" (interface v10).
  bool framesCover() const;
  Rect coverFrame() const;
  void drawSleepLabel() const;
  void renderFramedSleepScreen(const std::string& path) const;
  void renderLastScreenSleepScreen() const;
  void renderBlankSleepScreen() const;
  void renderOverlaySleepScreen(Bitmap* cover = nullptr) const;
  mutable bool monochromeFrame = false;
  bool canSnapshotOverlayBackground = false;
  // Redraw only: the recorded overlay background is already in the frame buffer.
  bool overlayBackgroundLoaded = false;
  bool overlayBackgroundAvailable = false;
  bool sleepPopupShown = false;
  std::string currentBookPath;
  bool fromTimeout = false;
  GfxRenderer::Orientation sleepPopupOrientation = GfxRenderer::Orientation::Portrait;
  SleepScreenPass pass = SleepScreenPass::Normal;
};
