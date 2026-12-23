#pragma once
#include <BookOrbitStatsQueue.h>
#include <Epub.h>
#include <Epub/FootnoteEntry.h>
#include <Epub/Page.h>
#include <Epub/Section.h>
#include <FontCacheManager.h>
#include <Memory.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "BackgroundBuildMemoryGuard.h"
#include "BookLoadingFeedback.h"
#include "BookOrbitPositionMinter.h"
#include "BookPageEstimate.h"
#include "BookReaderSettingsFile.h"
#include "BookmarkStore.h"
#include "ChapterGroupEstimate.h"
#include "DeferredGrayscale.h"
#include "EndOfBookOptions.h"
#include "EpubLinkReturnState.h"
#include "EpubReaderMenuModel.h"
#include "FootnoteLinkTargets.h"
#include "IdleTtfLookahead.h"
#include "ManualPageTurnQueue.h"
#include "PluginReaderEvents.h"
#include "ReaderButtonShortcuts.h"
#include "ReaderProgressKeeper.h"
#include "ReaderStatsSession.h"
#include "activities/Activity.h"
#include "activities/reader/ReaderPinchGesture.h"
#include "activities/reader/TouchReaderPreviewModel.h"
#include "components/OptionPopup.h"
#include "reading/BookReadingStats.h"
#include "reading/DailyReadingStats.h"
#include "reading/GlobalReadingStats.h"
#include "reading/ReadingSessionJournal.h"
#include "reading/ReadingSessionStats.h"
#include "reading/StableReadingPace.h"
#include "sync/KeptPosition.h"
#include "sync/SyncPending.h"
#include "util/RecentPages.h"

// Optional page prerender during the page-turn waveform (EEGO A4 only; the simulator runs
// it after the refresh). Build with -DORBITINK_READER_PRERENDER=0 for A/B measurements.
#ifndef ORBITINK_READER_PRERENDER
#if FREEINK_DEVICE_EEGO_A4 && !ORBITINK_DEVICE_METALIO_EINK4PLUS
#define ORBITINK_READER_PRERENDER 1
#else
#define ORBITINK_READER_PRERENDER 0
#endif
#endif

struct Clipping;
namespace ReaderUtils {
struct TouchPageTurn;
}

struct ToastRect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
};

class EpubReaderActivity final : public Activity {
  PluginReaderEvents pluginEvents;
#ifdef SIMULATOR
  friend struct BookmarkListSmokeTest;
  friend struct ReaderMenuOrientationSmokeTest;
  friend struct EpubReaderCompletionSmokeTest;
  friend struct ScreenCalibrationSmokeTest;
  friend struct ClippingSelectionSmokeTest;
#endif
 public:
  void requestUpdate(bool immediate = false) override {
    idleTtfReady.store(false, std::memory_order_relaxed);
    Activity::requestUpdate(immediate);
  }
  bool usesFullScreenReaderVerticalSwipes() const override { return true; }

  using ReaderSettingsSnapshot = BookReaderSettingsFile::ReaderSettingsSnapshot;
  using BookReaderSettingsData = BookReaderSettingsFile::BookReaderSettingsData;

 private:
  ReaderUtils::DeferredGrayscalePlanes deferredGrayscalePlanes;
  // The on-disk settings record also carries the dictionary family. Keeping it
  // out of the long-lived reader object matters on the C3: this activity is
  // allocated immediately before an EPUB section needs its largest block.
  // Dictionary children load and own the fixed name only while they are open.
  struct ActiveBookReaderSettingsData {
    bool hasAutoPageTurnInterval = false;
    uint16_t autoPageTurnSeconds = 0;
    bool hasCustomReaderSettings = false;
    uint32_t readerSettingsOverrideMask = 0;
    bool hasSafeModeOverride = false;
    bool hasRenderModeOverride = false;
    uint8_t renderMode = 0;
    ReaderSettingsSnapshot readerSettings;

    ActiveBookReaderSettingsData() = default;
    explicit ActiveBookReaderSettingsData(const BookReaderSettingsData& source)
        : hasAutoPageTurnInterval(source.hasAutoPageTurnInterval),
          autoPageTurnSeconds(source.autoPageTurnSeconds),
          hasCustomReaderSettings(source.hasCustomReaderSettings),
          readerSettingsOverrideMask(source.readerSettingsOverrideMask),
          hasSafeModeOverride(source.hasSafeModeOverride),
          hasRenderModeOverride(source.hasRenderModeOverride),
          renderMode(source.renderMode),
          readerSettings(source.readerSettings) {}
  };

  std::shared_ptr<Epub> epub;
  ActiveBookReaderSettingsData initialBookReaderSettings;
  std::unique_ptr<Section> section = nullptr;
  int currentSpineIndex = 0;
  int nextPageNumber = 0;
  int activeSectionFontId = 0;
  std::optional<uint16_t> pendingPageJump;
  // Set when navigating to a footnote href with a fragment (e.g. #note1).
  // Cleared on the next render after the new section loads and resolves it to a page.
  std::string pendingAnchor;
  std::string pendingFootnotePreviewAnchor;
  bool activeFootnotePreview = false;
  int pagesUntilFullRefresh = 0;
  // A Sync Progress return can leave non-reader UI on the panel. This is a
  // one-shot clean base for its first image page; normal image-page cleanup
  // uses pagesUntilFullRefresh independently.
  bool cleanImageBasePending = false;
  bool skipRecentBookUpdateOnEntry = false;
  // PSRAM boards: onEnter()'s app-state and Recent Books writes wait until the
  // first frame is out. flushDeferredEntryStorage() runs them from the first
  // loop() after that render, before any input is handled, and from every path
  // that leaves the reader or touches Recent Books earlier. It takes no lock.
  std::atomic<bool> entryStoragePending{false};
  std::atomic<bool> entryRenderFinished{false};
  void flushDeferredEntryStorage();
  int cachedSpineIndex = 0;
  int cachedChapterPageNumber = 0;
  int cachedTocIndex = -1;  // resolved against the old layout before a settings-driven reset
  int cachedChapterTotalPageCount = 0;
  std::optional<uint32_t> cachedVisibleTextOffset;
  // Consecutive status-bar edits retain one content anchor until navigation.
  std::optional<uint32_t> statusBarRelayoutOffset;
  int statusBarRelayoutSpine = -1;
  int statusBarRelayoutPage = -1;
  ChapterGroupEstimate chapterGroupEstimate;
  bool pendingRelayoutReposition = false;
  uint16_t cachedPageParagraphIndex = UINT16_MAX;
  uint16_t cachedPageParagraphOffset = 0;
  uint16_t cachedPageParagraphSpan = 0;
  std::atomic<uint8_t> pendingHeapShapeReaderRedrawStages{0};
  static constexpr uint8_t HEAP_SHAPE_REDRAW_CLIP = 1U << 0;
  static constexpr uint8_t HEAP_SHAPE_REDRAW_DICT = 1U << 1;
  unsigned long lastPageTurnTime = 0UL;
  unsigned long pageTurnDuration = 0UL;
  ManualPageTurnQueue pendingManualPageTurns;
  QueuedTurnRenderingState queuedTurnRendering;
  bool hyphenationPackChecked = false;
  bool checkHyphenationPack();
  // A position another reader left for this book (sync_parked.bin), offered
  // once the first page is on screen. Allocated only when one is found.
  std::unique_ptr<KeptPosition::Offer> keptOffer;
  bool keptOfferShown = false;
  bool offerKeptPosition();
  void applyKeptPosition(const KeptPosition::Offer& offer);
  unsigned long pageShownAtMs = 0UL;
  unsigned long lastRenderCompleteMs = 0UL;
  // The page the last complete render() put on the panel (section instance and
  // page), or page -1 when that render ended on anything else. A backdrop-only
  // render may recompose exactly this page without refreshing the panel.
  uint32_t panelPageSectionId = 0;
  int panelPage = -1;
  // One fixed ~2 KiB job replaces retaining deserialized pages across loop ticks.
  FontCacheManager::IdleScalableJob idleTtfJob;
  std::atomic<bool> idleTtfReady{false};
  // Section::instanceId() of the presented page, 0 = none. An id, not the Section's
  // address: a new Section can be allocated where a freed one lived.
  uint32_t idleTtfSectionId = 0;
  // Which pages to prepare next: ahead of the visible one, or behind it after a backward turn.
  IdleTtfLookahead idleTtfLookahead;
  int idleTtfFont = 0;
  void idlePrewarmTtf(int fontId, FontCacheManager& manager);
  // One adjacent page in the direction of travel. The idle glyph scan loads it
  // anyway, so the next render() can take ownership instead of making a second
  // SD read. S3 boards only: on the C3 a held page (a few KB of internal heap) would sit
  // through menus, dictionary and Wi-Fi sync flows whose heap floors are already tight.
  struct LookaheadPage {
    std::unique_ptr<Page> page;
    uint32_t sectionId = 0;
    int pageIndex = -1;
    uint32_t layoutSignature = 0;
    bool partial = false;
  };
  LookaheadPage lookaheadPage;
  bool lookaheadPageMatches(int pageIndex) const;
  const Page* peekLookaheadPage(int pageIndex) const;
  void retainLookaheadPage(std::unique_ptr<Page> page, int pageIndex);
  std::unique_ptr<Page> takeLookaheadPage(int pageIndex);
  void dropLookaheadPage();
  int idlePrewarmSpine = -1;
  int idlePrewarmPage = -1;
  int idlePrewarmFontId = 0;
  BookPageEstimate bookPageEstimate;
  StableReadingPace stableReadingPace;
  // A display fallback while fresh text pace or chapter density is unavailable.
  mutable uint32_t lastBookTimeLeftSeconds = 0;
  double stableTextPosition = 0;
  double stableTextTotal = 0;
  double pendingStableReadStart = 0;
  uint32_t pendingStableReadSeconds = 0;
  int pendingStableReadSpine = -1;
  int pendingStableReadPage = -1;
  bool hasStableTextPosition = false;
  int stableTextSpine = -1;
  int stableTextPage = -1;
  // Pass the current page's offsets when the caller just loaded it; null asks the section.
  void refreshStableTextProgress(const PageTextOffsets* shownOffsets = nullptr);
  // Text offsets of the page render() last loaded, read with the page in one file open.
  // Keyed by Section::instanceId() so a replaced section never matches.
  struct ShownPageTextOffsets {
    uint32_t sectionId = 0;
    int page = -1;
    PageTextOffsets offsets;
  };
  ShownPageTextOffsets shownPageTextOffsets;
  std::optional<uint32_t> visibleTextOffsetForPage(uint16_t page) const;
  // The session's reading time, pace samples, summary and BookOrbit page events.
  ReaderStatsSession statsSession;
  // Leaves the session summary (reading time, pages, progress) for Home.
  void offerSessionSummary();
  void startDailyReadingInterval();
  uint16_t lastAutoPageTurnIntervalSeconds = 0;
  bool bookHasCustomReaderSettings = false;
  bool bookHasAutoPageTurnInterval = false;
  bool bookHasRenderModeOverride = false;
  bool restoreGlobalReaderSettingsOnExit = false;
  ReaderSettingsSnapshot globalReaderSettingsBeforeBook;
  bool bookReaderSettingsSuspendedForGlobalEdit = false;
  ReaderSettingsSnapshot suspendedBookReaderSettings;
  BookReadingStats stats;
  GlobalReadingStats globalStats;
  bool bookStatsEnabled = true;
  bool statsTrackingActive = true;
  bool paceDirty = false;
  bool pendingStatsCommit = false;
  // Appends the session's BookOrbit page events to the book's queue. Called on exit, and
  // before the restarts that skip onExit().
  void flushBookOrbitReadingEvents();
  void syncStatsTrackingState();
  void commitReadingStatsSession();
  void finalizeReadingStatsOnExit();
  uint32_t globalStatsResetRevisionAtPanelOpen = 0;
  uint32_t ttfRenderGenerationAtPanelOpen = 0;
  bool pendingTtfRenderRelayout = false;
  void relayoutAfterTtfRenderChange();
  // Signals that the next render should reposition within the newly loaded section
  // based on a cross-book percentage jump.
  bool pendingPercentJump = false;
  // Normalized 0.0-1.0 progress within the target spine item, computed from book percentage.
  float pendingSpineProgress = 0.0f;
  std::optional<uint32_t> pendingReferenceUnitOffset;
  uint32_t pendingReferenceUnitCount = 0;
  // Last cached section rebuilt to index a link target (chapter + id), so it happens once.
  uint32_t lastAnchorRebuildKey = 0;
  bool pendingReferenceUnitsAreCharacters = false;
  std::optional<uint16_t> pendingResolvedReferencePage;
  uint16_t pendingParagraphIndex = UINT16_MAX;
  ReaderDrawerState touchReaderDrawerState{};
  std::unique_ptr<TouchReaderPreviewModel> touchReaderPreviewModel;
  bool touchReaderPreviewAllocationAttempted = false;
  uint16_t pendingClippingIndex = UINT16_MAX;
  bool pendingScreenshot = false;
  bool pendingSyncSaveError = false;
  bool automaticPageTurnActive = false;
  // Session-only display toggle. Layout continues to reserve the same status
  // lane, so switching it never changes the EPUB's page breaks.
  bool statusBarVisible = true;
  bool longPressMenuHandled = false;
  bool longPressBackHandled = false;
  bool longPowerButtonHandled = false;
  OptionPopup quickActionsPopup;
  ReaderButtonShortcuts readerButtonShortcuts;
  bool touchDictionaryLookupHandled = false;
  int pageLoadRetryCount = 0;
  enum class BookmarkFeedbackType : uint8_t {
    Added,
    Removed,
    LimitReached,
    Unavailable,
  };
  bool pendingBookmarkFeedback = false;
  BookmarkFeedbackType bookmarkFeedbackType = BookmarkFeedbackType::Added;
  unsigned long bookmarkFeedbackShowTime = 0UL;
  bool pendingCompletedFeedback = false;
  bool completedFeedbackIsFinished = false;
  unsigned long completedFeedbackShowTime = 0UL;
  bool pendingTiltPageTurnFeedback = false;
  bool tiltPageTurnFeedbackEnabled = false;
  bool homeButtonInReaderFeedback = false;
  unsigned long tiltPageTurnFeedbackShowTime = 0UL;
  bool pendingRenderModeToast = false;
  bool renderModeToastShown = false;
  bool pendingSafeModeToast = false;
  bool pendingFontDamagedToast = false;
  bool safeModeToastShown = false;
  uint8_t renderModeToastMode = 0;
  unsigned long renderModeToastShowTime = 0UL;
  std::unique_ptr<uint8_t[]> renderModeToastRegionBuffer;
  size_t renderModeToastRegionBufferSize = 0;
  ToastRect renderModeToastRegion;
  bool renderModeToastRegionSaved = false;
  int completionTriggerSpineIndex = -1;
  float completionTriggerSpineProgress = 1.0f;
  bool completionPromptQueued = false;
  bool completionPromptShown = false;
  bool completionTriggerSeenBelow = false;
  bool completionTriggerCrossed = false;
  bool lastAtOrPastCompletionTrigger = false;

  // Tracks whether this book is currently removed from Recent Books by the
  // removeReadBooksFromRecents feature (set at End-of-Book, cleared if paged back in).
  bool recentsEntryRemoved = false;
  // Set when the reader is left at end-of-book and SETTINGS.moveFinishedToReadFolder is on.
  // Consumed in onExit() to relocate the finished book into /Read/.
  bool pendingReadFolderMove = false;
  // The end screen owns these UI resources only while it is visible.
  std::unique_ptr<EndOfBookOptions> endOfBookOptions;
  std::atomic<bool> endOfBookMenuActive{false};

  // Footnote support
  std::vector<FootnoteEntry> currentPageFootnotes;
  ReaderPinchGesture pinchFontGesture;
  FootnoteLinkTargets currentPageFootnoteTouchTargets{};
  using SavedPosition = EpubLinkReturnState::Position;
  static constexpr int MAX_FOOTNOTE_DEPTH = EpubLinkReturnState::MAX_DEPTH;
  SavedPosition savedPositions[MAX_FOOTNOTE_DEPTH] = {};
  // Render can pop a failed preview. Only the depth is read without RenderLock.
  std::atomic<int> footnoteDepth{0};
  // Main-loop input only; the saved depth prevents a second pop after render recovery.
  int deferredFootnoteBackDepth = 0;

  // Viewport of the last render(), captured so loop()'s lazy partial-extension start
  // builds with identical layout parameters to the pages already rendered.
  uint16_t buildViewportWidth = 0;
  uint16_t buildViewportHeight = 0;
  // Set when the lazy extension failed to start or met an SD read error, so loop() does not
  // retry every tick.
  bool partialRebuildStartFailed = false;
  // Set when a background extension build aborted for low heap. startBuild() still succeeds in
  // that state -- it is the layout inside buildSomeMore() that runs out of memory -- so without
  // this flag loop() would restart the same doomed build every tick, and skipLoopDelay() would
  // hold the loop at full speed while it did. The reader keeps the pages already laid out; a
  // build is only re-attempted from render() if the reader actually pages past the watermark.
  bool partialRebuildAbortedForLowMemory = false;
  // One-shot guard for the silent restart used before EPUB layout fallback modes. The restart token
  // restores this guard after boot so the resumed attempt can fall through to those modes.
  bool lowMemoryPartialRestartAttempted = false;
  bool backgroundBuildPausedForLowMemory = false;
  BackgroundBuildMemoryGuard backgroundBuildMemoryGuard;
  // Input should win the next RenderLock race. Keep the incremental parser alive,
  // but do not start another background chunk until the requested render begins.
  std::atomic<bool> backgroundBuildYieldForInput{false};
  // A loan destroys page pixels. The loop normally recomposes under RenderLock;
  // failed storage recovery leaves this set until render() supplies a safe base.
  std::atomic<bool> pageBufferStale{false};
  void invalidatePageBufferAfterBuild(uint32_t loansBefore);
  bool backgroundBuildCanUsePageBuffer() const;
  bool renderQuickActionsPopup();
  void restoreStalePageBufferForInputLock();
  // Full-section next-chapter prefetch is speculative. A forward page turn may
  // stop it, but the visible build at the chapter boundary remains full-section.
  std::atomic<bool> silentPrefetchBuildActive{false};
  std::atomic<bool> silentPrefetchCancelRequested{false};
  std::atomic<bool> sectionBuildCancelRequested{false};
  std::atomic<bool> goHomeAfterBuildCancel{false};

  // Last position written, save debouncer and idle hand-off. PSRAM boards: a debounced
  // save that comes due inside render() is handed to the next idle loop, so its SD writes
  // do not hold RenderLock against the following page turn. The debouncer stays pending
  // meanwhile, which is what every synchronous flush (exit, sleep, restart, sync) saves
  // from. Past MAX_DEFERRED_SAVE_RENDERS the save runs in render() again, as without PSRAM.
  ReaderProgressKeeper progressKeeper;
  void saveDueProgressWhenIdle();
  // Records this book on the sync pending-push list once per reading session.
  // saveProgress() can run on the render task (low-heap restart), so it only
  // flags the mark; the main loop and onExit() write it.
  SyncPending::SessionMarker pendingSync;
  std::atomic<bool> pendingSyncDue{false};
  void flushPendingSyncMark();
  bool progressSaveRequiredAfterRelayout = false;
  // Adapted from Sichroteph/YACP commit 3f3c5fc42e794c021edb9832856ef98c2d2065b9
  // (MIT): retain one render-only strip instead of reallocating it on every
  // grayscale page. Internal-heap storage is released before section/index work;
  // PSRAM storage remains reusable for the reader activity lifetime.
  HeapByteBuffer grayscaleStripScratch;
  size_t grayscaleStripScratchSize = 0;
  bool grayscaleStripScratchInPsram = false;
  // Trigger/memoization concept adapted from Sichroteph/YACP commit
  // 3f3c5fc42e794c021edb9832856ef98c2d2065b9 (MIT).
  int preparedNextSpineIndex = -1;
  uint16_t preparedNextViewportWidth = 0;
  uint16_t preparedNextViewportHeight = 0;

  bool renderContents(std::unique_ptr<Page> page, int fontId, int orientedMarginTop, int orientedMarginRight,
                      int orientedMarginBottom, int orientedMarginLeft, bool updatePanel);

#if ORBITINK_READER_PRERENDER
  // Adapted from CrossPoint 1ecda60 (MIT): the page a turn is most likely to land on,
  // drawn into PSRAM while the panel runs the current page's gray waveform (EEGO A4).
  // A render uses it only when everything it was drawn from still holds (Key), and only
  // once. Text pages without highlights only.
  struct PagePrerender {
    struct Key {
      uint32_t sectionId = 0;
      int spine = -1;
      int page = -1;
      uint32_t layoutSignature = 0;
      int fontId = 0;
      int marginTop = 0, marginRight = 0, marginBottom = 0, marginLeft = 0;
      uint8_t orientation = 0;
      bool foregroundBlack = true;
      uint8_t textDarkness = 0, ruledLines = 0, lineHeightPercent = 0, publisherPageNumbers = 0;
      uint32_t clippingsRevision = 0;
      bool operator==(const Key& o) const {
        return sectionId == o.sectionId && spine == o.spine && page == o.page && layoutSignature == o.layoutSignature &&
               fontId == o.fontId && marginTop == o.marginTop && marginRight == o.marginRight &&
               marginBottom == o.marginBottom && marginLeft == o.marginLeft && orientation == o.orientation &&
               foregroundBlack == o.foregroundBlack && textDarkness == o.textDarkness && ruledLines == o.ruledLines &&
               lineHeightPercent == o.lineHeightPercent && publisherPageNumbers == o.publisherPageNumbers &&
               clippingsRevision == o.clippingsRevision;
      }
    };
    // What the idle work of the current gray pass draws: one page on from the page shown.
    struct Request {
      int fontId = 0;
      int marginTop = 0, marginRight = 0, marginBottom = 0, marginLeft = 0;
      bool foregroundBlack = true;
      int direction = 1;
    };
    HeapByteBuffer bw, lsb, msb;
    size_t planeBytes = 0;
    Request request;
    bool valid = false;
    Key key;
    // Field measurements, logged every PRERENDER_STATS_EVERY text pages.
    uint32_t pages = 0, hits = 0, prerendered = 0, idleMissed = 0, skipped = 0;
    uint32_t hitPrewarmMs = 0, hitComposeMs = 0, hitTotalMs = 0;
    uint32_t missPrewarmMs = 0, missComposeMs = 0, missTotalMs = 0;
    uint32_t prerenderMs = 0, prerenderMaxMs = 0;
  };
  static constexpr uint32_t PRERENDER_STATS_EVERY = 20;
  PagePrerender pagePrerender;
  // +1/-1 for the page turn the next render shows, 0 for any other repaint.
  int8_t pendingTurnDirection = 0;
  PagePrerender::Key prerenderKey(int spine, int page, int fontId, int marginTop, int marginRight, int marginBottom,
                                  int marginLeft, bool foregroundBlack) const;
  bool spineHasClippings(int spine) const;
  using PrerenderRequest = PagePrerender::Request;
  // Times one text page render and hands it to notePrerenderPage() when it ends.
  struct PrerenderPageTimer {
    EpubReaderActivity& self;
    int page;
    bool hit = false;
    unsigned long started = millis();
    unsigned long prewarmDone = 0;
    unsigned long composed = 0;
    const ReaderUtils::GrayPassExtras* extras = nullptr;
    explicit PrerenderPageTimer(EpubReaderActivity& owner)
        : self(owner), page(owner.section ? owner.section->currentPage : -1) {}
    PrerenderPageTimer(const PrerenderPageTimer&) = delete;
    PrerenderPageTimer& operator=(const PrerenderPageTimer&) = delete;
    ~PrerenderPageTimer();
  };
  // The gray pass inputs for a text page: stored planes on a hit, and the idle work.
  // Null when the page cannot be prerendered.
  ReaderUtils::GrayPassExtras* preparePrerenderPass(ReaderUtils::GrayPassExtras& extras, const Page& page, bool hit,
                                                    const PrerenderRequest& request);
  // Whether this render may show the prerendered page; drops it either way.
  bool takePrerenderedPage(const Page& page, int turnDirection, int fontId, int marginTop, int marginRight,
                           int marginBottom, int marginLeft);
  // Text pages only: images, publisher page numbers and highlights draw differently per pass.
  static bool canPrerenderPage(const Page& page);
  void notePrerenderPage(int page, bool hit, bool usedPlanes, bool idleRan, unsigned long prewarmMs,
                         unsigned long composeMs, unsigned long totalMs);
  bool ensurePrerenderBuffers(size_t planeBytes);
  void prerenderAdjacentPage(int fontId, int marginTop, int marginRight, int marginBottom, int marginLeft,
                             bool foregroundBlack, int direction);
#endif
  bool ensureGrayscaleStripScratch();
  void releaseGrayscaleStripScratch(bool force = false);
  void drawClippingHighlights(const Page& page, int fontId, int orientedMarginTop, int orientedMarginLeft) const;
  // Loose-matcher needles of BookOrbit-downloaded highlights (wordCount == 0) in one spine,
  // so a render reads each text from SD once per spine visit instead of on every draw. Keyed
  // by spine and ClippingStore::revision() (indices and text offsets are stable within one).
  struct ClippingNeedleCache {
    static constexpr uint8_t MAX_ENTRIES = 32;
    static constexpr size_t PSRAM_CAPACITY = 32U * 1024U;
    static constexpr size_t INTERNAL_CAPACITY = 2U * 1024U;
    struct Entry {
      uint16_t clippingIndex;
      uint16_t length;
      uint32_t offset;
    };
    HeapByteBuffer arena;
    uint32_t capacity = 0;
    uint32_t used = 0;
    uint32_t revision = 0;
    int spine = -1;
    bool allocationTried = false;
    uint8_t count = 0;
    std::array<Entry, MAX_ENTRIES> entries{};
  };
  mutable ClippingNeedleCache clippingNeedles;
  // False only when the text could not be read; needle then views the cache or scratch.
  bool clippingLooseNeedle(size_t index, const Clipping& clipping, std::string& scratch,
                           std::string_view& needle) const;
  void releaseClippingNeedles() const;
  void renderStatusBar() const;
  void refreshChapterGroupEstimate(uint16_t viewportWidth, uint16_t viewportHeight);
  bool resolveChapterGroupPageProgress(int& currentPage, int& pageCount, float& chapterProgress,
                                       bool& pageCountEstimated) const;
  bool isTocChapterDestination(int targetSpineIndex, const std::string& anchor) const;
  bool shouldUseFootnotePreview(int targetSpineIndex, const std::string& anchor) const;
  std::string footnotePreviewCacheSuffix(EpubRenderMode renderMode, const std::string& anchor) const;
  void clearFootnotePreviewState();
  // render() helpers: feedback screens, the Back cancel check and the low-memory restart of
  // a chapter build. Called on the render task, under its lock.
  void showPendingSyncSaveError();
  void queueLowMemoryLayoutAlert(bool goHomeOnBack);
  void showLowMemoryLayoutError();
  void showBuildError();
  void showIndexingPopup();
  bool cancelBuildForBack(bool& buildCancelledForBack);
  bool restartForLowMemoryLayout(int targetPage, int savedPage, int pageCount, const char* stage);
  void placeSectionOnPendingTarget();
  bool openSectionForRender(uint16_t viewportWidth, uint16_t viewportHeight, bool& buildCancelledForBack);
  bool catchUpRequestedPage(uint16_t viewportWidth, uint16_t viewportHeight, bool& buildCancelledForBack);
  bool drawLoadedPage(std::unique_ptr<Page> loadedPage, int marginTop, int marginRight, int marginBottom,
                      int marginLeft);
  void recordShownPage(uint16_t viewportWidth, uint16_t viewportHeight);
  // The first Back release read in a loop() pass. wasReleased() consumes a suppression,
  // so every phase of the pass shares this one result.
  struct BackReleaseLatch {
    std::optional<bool> released;
    bool read(MappedInputManager& input) {
      if (!released) released = input.wasReleased(MappedInputManager::Button::Back);
      return *released;
    }
  };
  // loop() phases; each returns false when loop() must stop this pass.
  bool advanceBackgroundSectionBuild();
  bool serviceQueuedFeedback();
  // Not a stop phase: returns whether the end-of-book screen is reached.
  bool updateEndOfBookState();
  bool runReaderButtonShortcuts();
  void handlePageTurnInput(const ReaderUtils::TouchPageTurn& touch);
  bool runPendingBackActions(const ReaderUtils::TouchPageTurn& touch, BackReleaseLatch& backRelease);
  bool runEndOfBookMenu(bool endOfBookMenuOpen);
  bool runAutomaticPageTurn(const ReaderUtils::TouchPageTurn& touch, bool confirmReleased, bool endOfBookMenuOpen,
                            BackReleaseLatch& backRelease);
  bool runConfirmInput(const ReaderUtils::TouchPageTurn& touch, bool confirmReleased, bool atEndOfBook,
                       bool endOfBookMenuOpen);
  bool runBackInput(const ReaderUtils::TouchPageTurn& touch, BackReleaseLatch& backRelease);
  void silentIndexNextChapterIfNeeded(uint16_t viewportWidth, uint16_t viewportHeight);
  void cancelSilentPrefetchForInput();
  bool restoreCurrentPageBufferAfterSilentIndex();
  // Larger batches are reserved for non-interactive work such as sleep-page preparation.
  static constexpr int BUILD_PAGES_PER_CHUNK = 8;
  // Interactive builds stop as soon as the requested page is ready and give the
  // main loop a chance to observe input between pages.
  static constexpr int INTERACTIVE_BUILD_PAGES_PER_CHUNK = 1;
  static constexpr int BACKGROUND_BUILD_PAGES_PER_TICK = 1;
  // How many pages to keep laid out ahead of the reader for a still-building section. A page
  // turn is ~1s on e-ink and a page builds in ~30ms, so the reader can't out-click the builder
  // -- a tiny buffer is enough. The background build stops once the watermark is this far
  // ahead and resumes as the reader advances; building unbounded instead locked up input by
  // monopolizing the RenderLock. A giant single-spine book therefore never finalizes its .bin
  // in one sitting -- instant reopen comes from Section::suspendBuild() persisting the pages
  // already laid out as a partial file on exit/sleep.
  static constexpr int BUILD_WINDOW_AHEAD = 5;
  // Reopening a partial does not immediately restart its whole-chapter extension build.
  // Start it only when the reader is close enough to need pages past the watermark.
  static constexpr int PARTIAL_REBUILD_START_MARGIN = 15;
  // Show the indexing popup when an initial build must lay out more than this many pages up front
  // (a deep resume/jump into a not-yet-built section), so it isn't a silent wait. Kept independent
  // of the small look-ahead window so ordinary landings stay popup-free.
  static constexpr int BUILD_POPUP_PAGE_THRESHOLD = 20;
  // Also show the popup when first building a spine larger than this (uncompressed bytes): its
  // whole HTML must be inflated before page 1 can lay out (the giant single-spine case), which is
  // a multi-second wait. Normal chapters are well under this and stay popup-free.
  static constexpr size_t BUILD_POPUP_BYTE_THRESHOLD = 96 * 1024;
  // If a build predicted to be fast still has not produced the requested page within this
  // window, show the popup while the blocking build continues.
  static constexpr unsigned long BUILD_POPUP_DEADLINE_MS = 1000;
  // Only true during the blocking build-to-target phase. The parser retains the callback during
  // background indexing, so this guard prevents it from drawing over an already-visible page.
  bool buildPopupPending = false;
  void showBuildPopup();
  // Remap the cached reading position once the saved paragraph and prior readable watermark are rebuilt
  // (used after a settings change re-paginates a chapter). Returns true if currentPage moved.
  bool isRelayoutCatchUpComplete() const;
  bool applyDeferredReposition();
  // Saves are suppressed while a footnote preview is on screen so the preview's own
  // position cannot overwrite the reader's. Set allowDuringFootnotePreview for the
  // deliberate on-exit save of the pre-footnote origin, which is the position the
  // suppression exists to protect.
  bool saveProgress(int spineIndex, int currentPage, int pageCount, bool allowDuringFootnotePreview = false);
  bool queueProgressSave(int spineIndex, int currentPage, int pageCount, bool forceSave = false);
  // Caller holds RenderLock, including the render-task low-memory path.
  bool checkpointReadingStatsBeforeRestart();
  bool saveProgressBeforeRestart();
  bool saveReadingProgress();
  bool saveLinkStack() const;
  void loadLinkStack();

  // The reading menu's "Recent pages" (Matcha Reader): the places last read in this book,
  // kept in <cache>/recent_pages.bin. Noted by the render task under the render lock, read by
  // the main loop for the menu: the mutex guards the list itself, never held with RenderLock.
  RecentPages recentPages;
  mutable std::mutex recentPagesMutex;
  void noteRecentPage(int spineIndex, int page, int pageCount);
  bool hasRecentPages() const;
  void openRecentPages(bool returnToReaderMenu);
  void goToRecentPage(int index);
  void saveRecentPages() const;
  void loadRecentPages();

  // How a position mint went (see BookOrbitPositionMinter::Outcome).
  using PositionMint = BookOrbitPositionMinter::Outcome;
  BookOrbitPositionMinter positionMinter;

  // Mints the BookOrbit xpointer for a highlight just added to the clipping store. Done here
  // rather than at sync time because it walks the chapter's HTML structure, which is nearly
  // free while this activity already has the chapter open (see BookOrbitAnnotationStore).
  // Callers on the render task (the backfills) must say so: the walk runs under a framebuffer
  // loan, which takes the RenderLock unless it is already held.
  PositionMint recordAnnotationPosition(size_t clippingIndex, uint16_t paragraphIndex, const std::string& highlightText,
                                        bool onRenderTask = false);

  // Mints the BookOrbit position for a bookmark just added, from the current page's visible
  // text offset (see BookOrbitBookmarkStore). Same render-task contract as above.
  PositionMint recordBookmarkPosition(const Bookmark& bookmark, bool onRenderTask = false);

  // Runs `resolve` with the framebuffer lent to it, when the heap allows (false otherwise).
  // Off the render task it then recomposes the page in RAM; on it, the caller does, once its
  // own locals are gone.
  template <typename Resolve>
  bool mintPositionWithFrameBufferLent(bool onRenderTask, Resolve&& resolve);

  // Stamps a position onto one highlight made before this feature existed, or before a book was
  // moved. Runs once per chapter per session, after the page is on screen -- unless memory is
  // short at that moment, in which case a later page turn retries. Returns true when the
  // framebuffer was lent and the page must be recomposed.
  bool backfillAnnotationPositions();

  // Same pattern for bookmarks: stamps legacy ones (timestamp 0) and mints missing positions,
  // one per chapter visit.
  bool backfillBookmarkPositions();
  void cacheCurrentSectionPosition();
  void pauseReadingPaceTimer(const char* reason = "unknown");
  void resumeReadingPaceTimer(const char* reason = "unknown");
  void armReadingPaceWarmup(const char* reason = "unknown");
  bool forwardPageReadElapsed(uint32_t& seconds, const char* source) const;
  bool currentPageReadingSecondsForStats(uint32_t& seconds, const char* source) const;
  void recordCurrentPageReadingTime(const char* source = "unknown", bool deferStorage = false);
  void flushDeferredReadingStats(bool allowCheckpoint = true);
  void checkpointReadingStatsWhenIdle();
  void recordForwardPagePaceSample(uint32_t seconds, const char* source);
  void capturePageStatEvent(uint32_t dwellSeconds, uint32_t shownSeconds);  // counted (capped) and real time on screen
  // The visible page's view as a BookOrbit event (KOReader rule, bookOrbitPageSeconds).
  void captureCurrentPageStatEvent();
  bool getTimeLeftPaceSeconds(float& avgSeconds, const char*& source, uint16_t& sampleCount) const;
  void refreshBookPageEstimate();
  bool estimateRemainingTimeLeftPages(bool bookEstimate, float& remainingPages) const;
  bool estimateTimeLeftSeconds(bool bookEstimate, uint32_t& seconds) const;
  bool formatTimeLeftLabel(char* buf, size_t len, bool bookEstimate) const;
  void refreshCachedTimeLeftEstimate();
  void applyBookStatsEditsFromDisk();
  void handleBookStatsReturn(bool returnToReaderMenu);
  void resetCurrentBookStatsAfterDelete();
  void openFileTransfer();
  void openAutoPageTurnIntervalPicker(bool ignoreInitialConfirmRelease = false, bool returnToReaderMenu = false);
  void startClipSelection(const DictionaryClippingRequest* dictionaryRequest = nullptr,
                          bool ignoreInitialBackRelease = false);
  void resetReadingPaceData();
  void captureGlobalReaderSettings();
  void restoreGlobalReaderSettings();
  void loadBookReaderSettings();
  void saveCurrentBookReaderSettings();
  void saveDictionaryFontForBook(const char* familyName, uint8_t pointSize);
  void persistReaderSdFontSettings();
  bool saveGlobalSettingsPreservingBookOverrides();
  bool beginGlobalSettingsEdit();
  void endGlobalSettingsEdit();
  static void saveReaderOptionsForBook(void* ctx);
  static void saveDictionaryFontForBookReader(void* ctx, const char* familyName, uint8_t pointSize);
  static void persistReaderSdFontSettingsForBook(void* ctx);
  static void saveGlobalSettingsForBookReader(void* ctx);
  static void beginGlobalSettingsEditForBookReader(void* ctx);
  static void endGlobalSettingsEditForBookReader(void* ctx);
  // Jump to a percentage of the book (0.0-100.0, two decimals meaningful), mapping it to spine and page.
  void jumpToPercent(float percent);
  void jumpToStablePage(uint32_t page);
  void reindexCurrentSection();
  void prepareCurrentSectionForRelayout(bool preserveStatusBarAnchor = false);
  void executeReaderQuickAction(CrossPointSettings::LONG_PRESS_MENU_ACTION action,
                                bool dictionaryLookupFramebufferContainsPage = true,
                                QuickLockTrigger quickLockTrigger = QuickLockTrigger::LongMenu);
  void openQuickActionsPopup();
  void executeFootnoteQuickAction(bool suppressInitialPowerRelease = false);
  // True while the end-of-book suggestion menu covers the last page.
  bool endOfBookMenuShown() const;
  void openFootnoteSelect(bool returnToReaderMenu);
  bool handlePinchFontResize();
  void resetPinchFontGesture();
  void buildFootnoteTouchTargets(const Page& page, int fontId, int orientedMarginTop, int orientedMarginLeft);
  bool handleTouchFootnoteLink(int touchX, int touchY);
  void suppressPowerShortcutRelease();
  bool consumeLongPowerButtonRelease();
  bool consumeLongPowerButtonHold();
  bool executeShortPowerButtonAction();
  bool executeLongPowerButtonAction();
  void handleClippingJump(const ClippingJumpResult& clipping);
  bool handleTouchDictionaryLookup();
  void openWordSelect(bool framebufferContainsPage, int initialTouchX = -1, int initialTouchY = -1,
                      bool autoLookupInitialWord = false);
  std::unique_ptr<Page> reloadDictionaryLookupPage(int pageOffset = 0);
  static std::unique_ptr<Page> reloadDictionaryLookupPageCallback(void* context, int pageOffset);
  // R3 annotations: Return to book, or a swap between the bookmark and clipping lists.
  bool handleAnnotationsNav(const ActivityResult& result, bool returnToReaderMenu);
  // Gives the Sommaire screens (chapters, bookmarks, notes) the book's title and position.
  void publishContentsContext();
  void onReaderMenuConfirm(EpubReaderMenuAction action, bool returnToReaderMenu = false,
                           const PendingOverlayResume* replacementResume = nullptr);
  // onReaderMenuConfirm() hands each action to its family.
  void onReaderMenuSettingsAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuNavigationAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuShareAction(EpubReaderMenuAction action, bool returnToReaderMenu,
                               const PendingOverlayResume* replacementResume);
  void onReaderMenuWordsAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuDeleteAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuResetAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuBookStatusAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  void onReaderMenuSyncAction(EpubReaderMenuAction action, bool returnToReaderMenu,
                              const PendingOverlayResume* replacementResume);
  void onReaderMenuBookOrbitSyncAction(EpubReaderMenuAction action, bool returnToReaderMenu,
                                       const PendingOverlayResume* replacementResume);
  void onReaderMenuBookmarkAction(EpubReaderMenuAction action, bool returnToReaderMenu);
  // Opens the reader menu for the current position (short-press Confirm)
  void openReaderMenu();
  void applyOrientation(uint8_t orientation);
  bool handleEndOfBookPageTurn(bool isForwardTurn);
  void requestManualPageTurn(bool isForwardTurn, const char* source);
  bool drainPendingManualPageTurn();
  void clearPendingManualPageTurns(bool requestRecoveryRedraw = true);
  void finishManualPageTurnBrakeIfReady();
  void cancelSilentNextChapterPrefetchForForwardTurn();
  bool isAtBookStart() const;
  void pageTurn(bool isForwardTurn, const char* source = "unknown");
  float getCurrentBookProgressPercent() const;
  // True when the open section's page count is final: neither still being built nor a partial
  // cache from an earlier session, whose counts are only the pages laid out so far.
  bool sectionTotalIsExact() const { return section && !section->isBuilding() && !section->isPartial(); }
  // ProgressMapper::lastContentSpineIndex of the open book, found on the first end-of-chapter page
  // near the end (-1 until then).
  mutable int cachedLastContentSpine = -1;
  // Chapter starts on the book progress bar (util/ChapterMarks.h), read once from the
  // contents; again if the book's X-locations change the progress scale.
  mutable std::vector<uint16_t> chapterMarks;
  mutable bool chapterMarksLoaded = false;
  mutable bool chapterMarksFromLocations = false;
  const std::vector<uint16_t>* bookChapterMarks() const;
  // Caller holds RenderLock. Matches the status bar's chapter-group title.
  std::string currentChapterTitle() const;
  // The TOC entry of the current chapter group's title spine, memoized per spine because
  // the lookup reads book.bin. Cleared on book open/close and footnote preview changes.
  struct ChapterTitleMemo {
    int spine = -1;
    int tocIndex = -1;
    std::string title;
  };
  mutable ChapterTitleMemo chapterTitleMemo;
  int chapterTitleTocIndex(const std::string*& title) const;
  void invalidateChapterTitle();
  void initializeCompletionPromptTrigger();
  bool isAtOrPastCompletionTrigger() const;
  bool shouldQueueCompletionPromptOnChapterExit() const;
  void queueCompletionPromptIfNeeded();
  void setBookCompleted(bool isCompleted);
  void showCompletedFeedback(bool isCompleted);
  void showTiltPageTurnFeedback(bool enabled);
  // Shared dismissal rule for the transient bookmark/completed/tilt confirmations.
  bool transientFeedbackDismissed(unsigned long showTimeMs) const;
  void toggleHomeButtonInReader();
  void showRenderModeToast(uint8_t renderMode);
  void showSafeModeToast();
  bool storeRenderModeToastRegion(const char* msg);
  void drawRenderModeToastBuffer(const char* msg);
  bool restoreRenderModeToastRegion();

  // Footnote navigation
  void navigateToHref(const std::string& href, bool savePosition = false, bool preferFootnotePreview = false);
  bool restoreSavedPosition(int deferredDepth = 0);

  BookLoadingFeedback openingFeedback;
  bool showOpeningFeedback() {
    if (!openingFeedback.showIfPending(renderer)) return false;
    pagesUntilFullRefresh = 0;
    return true;
  }

 public:
  explicit EpubReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Epub> epub,
                              const BookReaderSettingsData& readerSettings, int initialRefreshCountdown,
                              bool cleanImageBaseOnEntry = false, bool skipRecentBookUpdateOnEntry = false,
                              BookLoadingFeedback openingFeedback = {})
      : Activity("EpubReader", renderer, mappedInput),
        epub(std::move(epub)),
        initialBookReaderSettings(readerSettings),
        pagesUntilFullRefresh(initialRefreshCountdown),
        cleanImageBasePending(cleanImageBaseOnEntry),
        skipRecentBookUpdateOnEntry(skipRecentBookUpdateOnEntry),
        openingFeedback(openingFeedback) {}
  void onEnter() override;
  void onExit() override;
  void prepareForSleep() override {
    if (!saveReadingProgress()) LOG_ERR("PEVT", "Reader progress save failed before sleep");
    pluginEvents.poll(getCurrentBookPath());
    pluginEvents.flush(getCurrentBookPath());
  }
  void loop() override;
  void render(RenderLock&& lock) override;
  bool handleTwoFingerSwipeAction(CrossPointSettings::TWO_FINGER_SWIPE_ACTION action) override;
  bool handleTwoFingerRotation(bool clockwise) override;
  bool prepareManualRefresh() override {
    pagesUntilFullRefresh = -1;
    cleanImageBasePending = true;
    return true;
  }
  bool preventAutoSleep() override { return automaticPageTurnActive; }
  // Hold the loop hot only while the build has work this loop would do: a kept-alive
  // build sitting outside the lookahead window is dormant, and reporting it here would
  // pin the CPU at full clock (no power saving, yield-only loop) for the whole read.
  // Mirrors the tick condition in loop(): catch-up phase, or watermark inside the window.
  // Caller must own RenderLock: render() can replace or finalize section.
  bool sectionBuildWantsTick() const {
    return section && section->isBuilding() &&
           (!section->activeBuildHasCaughtReadablePages() ||
            static_cast<int>(section->pageCount) < section->currentPage + BUILD_WINDOW_AHEAD);
  }
  bool backgroundSectionBuildHasHeap();
  void idlePrewarmNextPage();
  bool skipLoopDelay() override {
    return backgroundBuildCanUsePageBuffer() && sectionBuildWantsTick() && !backgroundBuildPausedForLowMemory &&
           !backgroundBuildYieldForInput.load(std::memory_order_relaxed);
  }
  bool isReaderActivity() const override { return true; }
  bool isBookReaderActivity() const override { return true; }
  bool usesMenuButtonOrientation() const override;
  bool isEpubReaderActivity() const override { return true; }
  bool checkpointForUsbSync() { return saveProgressBeforeRestart(); }
  void onInputLockChanged(bool locked) override;
  void onUserInput() override;
  bool handleQuickLockUnlock(QuickLockTrigger trigger) override;
  bool canSnapshotForSleepOverlay() const override { return true; }
  bool allowPowerAsConfirmInReaderMode() const override { return quickActionsPopup.isActive(); }
  bool blocksGlobalInput() const override { return quickActionsPopup.isActive(); }
  bool handleShortcutAction(CrossPointSettings::SHORT_PWRBTN action) override;
  bool openReaderSettingsMenu() override {
    if (!epub) {
      return false;
    }
    openReaderMenu();
    return true;
  }
  bool handleShortcutAction(uint8_t action) override;
  std::string getCurrentBookPath() const override { return epub ? epub->getPath() : std::string{}; }
  std::string getCurrentBookTitle() const override { return epub ? epub->getTitle() : std::string{}; }
  bool getFrontlightPanelBookDetails(FrontlightPanelBookDetails& details) override;
  std::unique_ptr<Activity> createFrontlightReadingStatsActivity() override;
  void onFrontlightPanelOpened() override;
  void onFrontlightPanelClosed() override;
  void onBackdropRenderedForOverlay() override { pageShownAtMs = 0UL; }
  bool renderBackdropForOverlay(RenderLock&) override;
  void persistGlobalSettings() override { saveGlobalSettingsPreservingBookOverrides(); }
  bool onFrontlightGlobalSettingsOpened() override { return beginGlobalSettingsEdit(); }
  void onFrontlightGlobalSettingsClosed() override { endGlobalSettingsEdit(); }
  bool handleFrontlightPanelResult(const FrontlightPanelResult& result) override;
  bool handleExternalReaderMenuAction(uint8_t action) override;
  bool restorePendingOverlay(const PendingOverlayResume& resume) override;
  void setAutoPageTurnIntervalSeconds(uint16_t seconds);
  uint16_t getAutoPageTurnIntervalSeconds() const;

  // Renders the last saved page to the frame buffer without flushing to display.
  // Used by SleepActivity to prepare the background for the overlay sleep mode.
  // Returns false if the page cannot be loaded (missing cache / file error).
  static bool drawCurrentPageToBuffer(const std::string& filePath, GfxRenderer& renderer);
  static BookReaderSettingsData readBookReaderSettings(const Epub& epub);
  using BookSettingsReadStatus = BookReaderSettingsFile::ReadStatus;
  // Read only this cache's settings record; no EPUB parsing, migration or history scan.
  static BookReaderSettingsData readBookReaderSettingsForSupport(const std::string& cachePath,
                                                                 BookSettingsReadStatus& status);
  static uint8_t loadBookRenderMode(const std::string& filePath);
  static uint8_t loadBookRenderMode(const Epub& epub);
  static bool saveBookRenderMode(const std::string& filePath, uint8_t renderMode);
  static bool resetBookReaderSettings(const std::string& filePath);
  ScreenshotInfo getScreenshotInfo() const override;
};
