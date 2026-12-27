"""Execute the production reader idle function with deterministic boundary doubles."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
source = (root / "src/activities/reader/EpubReaderActivity.cpp").read_text()


def method(signature):
    start = source.index(signature)
    end, depth = source.index("{", start) + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


functions = "\n".join(method(signature) for signature in (
    "void EpubReaderActivity::idlePrewarmNextPage(",
    "void EpubReaderActivity::idlePrewarmTtf(",
    "bool EpubReaderActivity::lookaheadPageMatches(",
    "const Page* EpubReaderActivity::peekLookaheadPage(",
    "void EpubReaderActivity::retainLookaheadPage(",
    "std::unique_ptr<Page> EpubReaderActivity::takeLookaheadPage(",
    "void EpubReaderActivity::dropLookaheadPage(",
))
# Every repaint and failed render must invalidate the previous successful page: render()
# clears the flag before it draws, and only a page drawn by drawLoadedPage() sets it again.
render = method("void EpubReaderActivity::render(RenderLock&& lock)")
assert render.index("idleTtfReady.store(false") < render.index("drawLoadedPage(")
assert "idleTtfReady.store(true" not in render
assert "idleTtfReady.store(true" in method("bool EpubReaderActivity::drawLoadedPage(")
header = (root / "src/activities/reader/EpubReaderActivity.h").read_text()
request = header[header.index("void requestUpdate(bool immediate"):]
assert request.index("idleTtfReady.store(false") < request.index("Activity::requestUpdate(immediate)")
slot = header[header.index("  struct LookaheadPage {"):header.index("  int idlePrewarmSpine")]
lookahead = (root / "src/activities/reader/IdleTtfLookahead.h").read_text()
code = lookahead.replace("#pragma once", "") + r'''
#include <atomic>
#include <cassert>
#include <cstdint>
#include <memory>
#define LOG_DBG(...) ((void)0)
namespace metrics {
enum class Counter { MemoryFallbacks, LookaheadUsed, LookaheadDiscarded };
inline int counted[3] = {};
inline void add(Counter c) { ++counted[static_cast<int>(c)]; }
}  // namespace metrics
unsigned long millis() { return 100; }
bool edge = false;
bool idleFontInputWakePending() { return edge; }
struct MemoryBudget {
  struct Heap { int freeHeap, maxAllocHeap; };
  enum class Guard { PagePreparation, PreviousPage };
  static Heap snapshot() { return {1, 1}; }
  static bool hasHeap(Heap, int, int) { return heap; }
  static bool noteGuard(Guard, bool allowed, int, int) { return allowed; }
  static inline bool heap = true;
};
constexpr int IDLE_SD_FONT_PREWARM_MIN_FREE = 1, IDLE_SD_FONT_PREWARM_MIN_MAX_ALLOC = 1;
struct HalScalableFont { struct IdlePrewarmScope {}; };
struct FontCacheManager {
  enum class PreparationPolicy { IdleScalable };
  enum class IdleResult { Complete, Yielded, Failed };
  struct IdleScalableJob { int count = 0; void reset() { count = 0; } };
  bool isScalableFont(int) const { return false; }
  struct Scope { void endScanAndPrewarm() {} void endScanForIdle(IdleScalableJob& j) { j.count = 1; } };
  Scope createPrewarmScope() { return {}; }
  Scope createPrewarmScope(PreparationPolicy) { return {}; }
  int slices = 0;
  IdleResult result = IdleResult::Complete;
  IdleResult prewarmIdleSlice(IdleScalableJob&, bool (*yield)(void*), void* ctx, int, bool (*)(void*)) {
    ++slices; return yield(ctx) ? IdleResult::Yielded : result;
  }
};
struct Renderer {
  bool present = true;
  FontCacheManager* manager = nullptr;
  FontCacheManager* getFontCacheManager() { return manager; }
  bool isSdCardFont(int) const { return true; }
  bool hasFrameBuffer() { return present; }
};
constexpr int IDLE_SD_FONT_PREWARM_DELAY_MS = 10;
struct Settings { int getReaderFontId() { return 1; } } SETTINGS;
struct RenderLock {
  enum class Mode { Try };
  template<class T> RenderLock(T&, Mode) {}
  bool ownsLock() const { return true; }
};
struct Page {
  bool renderText(Renderer&, int, int, int) const { return true; }
  bool renderText(Renderer&, int, int, int, bool, bool (*stop)(void*), void* ctx) const { return !stop(ctx); }
};
struct Section {
  int currentPage = 0, pageCount = 10, loads = 0, lastLoaded = -1;
  bool building = false, failed = false, partial = false;
  uint32_t id = 1, signature = 2;
  uint32_t instanceId() const { return id; }
  uint32_t layoutSignature() const { return signature; }
  bool isPartial() const { return partial; }
  bool isBuilding() { return building; }
  std::unique_ptr<Page> loadPage(int index) { ++loads; lastLoaded = index; return failed ? nullptr : std::make_unique<Page>(); }
};
struct EpubReaderActivity {
  std::unique_ptr<Section> section = std::make_unique<Section>();
  std::atomic<bool> idleTtfReady{true}, pageBufferStale{false};
  uint32_t idleTtfSectionId = section->instanceId();
  int currentSpineIndex = 0, idleTtfFont = 1;
  IdleTtfLookahead idleTtfLookahead;
  EpubReaderActivity() { idleTtfLookahead.presented(0, 0, section->pageCount); }
  // What render() does once a page is on the panel.
  void present(int page) {
    section->currentPage = page;
    idleTtfLookahead.presented(currentSpineIndex, page, section->pageCount);
  }
  bool activeFootnotePreview = false, automaticPageTurnActive = false;
  Renderer renderer;
  struct Input { bool pending = false; bool hasPendingActivity() const { return pending; } } mappedInput;
  FontCacheManager::IdleScalableJob idleTtfJob;
''' + slot + r'''
  int idlePrewarmSpine = -1, idlePrewarmPage = -1, idlePrewarmFontId = -1;
  int activeSectionFontId = 1, lastRenderCompleteMs = 1;
  void idlePrewarmNextPage();
  void idlePrewarmTtf(int, FontCacheManager&);
};
'''
code += functions
code += r'''
int main() {
  const auto blocked = [](auto mutate) {
    EpubReaderActivity r; FontCacheManager f; mutate(r);
    r.idlePrewarmTtf(1, f); assert(f.slices == 0);
    if (r.section) assert(r.section->loads == 0);
  };
  blocked([](auto& r) { r.section.reset(); });
  blocked([](auto& r) { r.idleTtfSectionId = 0; });
  // A new Section (even one allocated where the presented one lived) has a new id.
  blocked([](auto& r) { r.section->id = 2; });
  blocked([](auto& r) { r.currentSpineIndex = 1; });
  blocked([](auto& r) { r.section->currentPage = 1; });
  blocked([](auto& r) { r.idleTtfFont = 2; });
  blocked([](auto& r) { r.section->building = true; });
  blocked([](auto& r) { r.idleTtfReady = false; });
  blocked([](auto& r) { r.pageBufferStale = true; });
  blocked([](auto& r) { r.renderer.present = false; });
  blocked([](auto& r) { r.activeFootnotePreview = true; });
  blocked([](auto& r) { r.automaticPageTurnActive = true; });
  blocked([](auto& r) { r.mappedInput.pending = true; });
  blocked([](auto& r) { for (int i = 0; i < 5; ++i) r.idleTtfLookahead.advance(); });
  blocked([](auto& r) { r.section->pageCount = 1; });
  edge = true; blocked([](auto&) {}); edge = false;
  MemoryBudget::heap = false; blocked([](auto&) {}); MemoryBudget::heap = true;
  EpubReaderActivity r; FontCacheManager f;
  for (int i = 0; i < 10; ++i) r.idlePrewarmTtf(1, f);
  assert(f.slices == 5 && r.section->loads == 5 && r.section->lastLoaded == 5);
  // Only the page after the visible one is offered to the one-slot page cache.
  assert(r.peekLookaheadPage(1) && !r.peekLookaheadPage(2));
  assert(r.takeLookaheadPage(1) && !r.takeLookaheadPage(1));
  // A backward page turn prepares the pages before the new one, and keeps only the nearest.
  EpubReaderActivity back; back.present(7);
  back.idleTtfLookahead.noteTurn(false, 0, 6); back.present(6);
  for (int i = 0; i < 10; ++i) back.idlePrewarmTtf(1, f);
  assert(back.section->loads == 5 && back.section->lastLoaded == 1);
  assert(back.peekLookaheadPage(5));
  // A repeated scan and the actual backward turn reuse the original deserialization.
  back.present(6);
  back.idlePrewarmTtf(1, f);
  back.section->currentPage = 5;
  auto displayed = back.takeLookaheadPage(5);
  if (!displayed) displayed = back.section->loadPage(5);
  assert(displayed && back.section->loads == 5 && !back.peekLookaheadPage(5));
  const auto checkInvalidation = [](auto invalidate) {
    EpubReaderActivity reader;
    reader.present(4);
    reader.retainLookaheadPage(std::make_unique<Page>(), 3);
    assert(reader.peekLookaheadPage(3));
    invalidate(*reader.section);
    assert(!reader.takeLookaheadPage(3) && !reader.lookaheadPage.page);
  };
  checkInvalidation([](Section& s) { ++s.id; });
  checkInvalidation([](Section& s) { ++s.signature; });
  checkInvalidation([](Section& s) { s.partial = true; });
  checkInvalidation([](Section& s) { s.building = true; });
  EpubReaderActivity guarded;
  guarded.present(4);
  const auto counted = [](metrics::Counter c) { return metrics::counted[static_cast<int>(c)]; };
  const int fallbacks = counted(metrics::Counter::MemoryFallbacks);
  const int used = counted(metrics::Counter::LookaheadUsed);
  const int discarded = counted(metrics::Counter::LookaheadDiscarded);
  MemoryBudget::heap = false;
  guarded.retainLookaheadPage(std::make_unique<Page>(), 3);
  assert(!guarded.lookaheadPage.page);
  assert(counted(metrics::Counter::MemoryFallbacks) == fallbacks + 1);  // Diagnostics counts the refusal
  MemoryBudget::heap = true;
  guarded.retainLookaheadPage(std::make_unique<Page>(), 2);
  assert(!guarded.lookaheadPage.page);
  guarded.retainLookaheadPage(std::make_unique<Page>(), 3);
  assert(!guarded.takeLookaheadPage(5) && !guarded.lookaheadPage.page);
  // A page read ahead and thrown away counts as discarded; one shown counts as used.
  assert(counted(metrics::Counter::LookaheadDiscarded) == discarded + 1);
  guarded.retainLookaheadPage(std::make_unique<Page>(), 3);
  assert(guarded.takeLookaheadPage(3));
  assert(counted(metrics::Counter::LookaheadUsed) == used + 1);
  assert(counted(metrics::Counter::LookaheadDiscarded) == discarded + 1);
  EpubReaderActivity sd;
  sd.present(7);
  sd.idleTtfLookahead.noteTurn(false, 0, 6); sd.present(6);
  sd.idlePrewarmNextPage();
  assert(sd.section->loads == 0);
  sd.renderer.manager = &f;
  sd.idlePrewarmNextPage();
  assert(sd.section->loads == 1 && sd.peekLookaheadPage(5));
  sd.idlePrewarmPage = -1;  // re-scan after a repaint
  sd.idlePrewarmNextPage();
  sd.section->currentPage = 5;
  assert(sd.takeLookaheadPage(5) && sd.section->loads == 1);
  // It stops at the chapter's first page.
  EpubReaderActivity start; start.present(3);
  start.idleTtfLookahead.noteTurn(false, 0, 2); start.present(2);
  for (int i = 0; i < 10; ++i) start.idlePrewarmTtf(1, f);
  assert(start.section->loads == 2 && start.section->lastLoaded == 0);
  // Entering the previous chapter backwards lands on its last page and keeps going back.
  EpubReaderActivity previous; previous.currentSpineIndex = 1; previous.present(0);
  previous.currentSpineIndex = 0; previous.idleTtfLookahead.noteTurn(false, 0, -1); previous.present(9);
  previous.idlePrewarmTtf(1, f);
  assert(previous.section->lastLoaded == 8);
  // A jump to an earlier page, a repaint of page zero and a forward turn all read forward.
  EpubReaderActivity jump; jump.present(7); jump.present(4);
  jump.idlePrewarmTtf(1, f); assert(jump.section->lastLoaded == 5);
  EpubReaderActivity first; first.present(1);
  first.idleTtfLookahead.noteTurn(false, 0, 0); first.present(0);
  first.idlePrewarmTtf(1, f); assert(first.section->lastLoaded == 1);
  EpubReaderActivity forward; forward.present(7);
  forward.idleTtfLookahead.noteTurn(false, 0, 6); forward.present(6);
  forward.idleTtfLookahead.noteTurn(true, 0, 7); forward.present(7);
  forward.idlePrewarmTtf(1, f); assert(forward.section->lastLoaded == 8);
  // A repaint of the same page keeps the direction.
  EpubReaderActivity repaint; repaint.present(7);
  repaint.idleTtfLookahead.noteTurn(false, 0, 6); repaint.present(6); repaint.present(6);
  repaint.idlePrewarmTtf(1, f); assert(repaint.section->lastLoaded == 5);
  EpubReaderActivity failed; failed.section->failed = true;
  failed.idlePrewarmTtf(1, f); assert(!failed.idleTtfReady && failed.section->loads == 1);
  failed.idlePrewarmTtf(1, f); assert(failed.section->loads == 1);
  EpubReaderActivity raster; f.result = FontCacheManager::IdleResult::Failed;
  raster.idlePrewarmTtf(1, f); assert(!raster.idleTtfReady && raster.idleTtfJob.count == 0);
  EpubReaderActivity resumed; f.result = FontCacheManager::IdleResult::Yielded;
  resumed.idlePrewarmTtf(1, f); resumed.idlePrewarmTtf(1, f);
  assert(resumed.section->loads == 1 && resumed.idleTtfLookahead.targetPage(10) == 1);
}
'''
with tempfile.TemporaryDirectory(prefix="crossink-idle-guards-") as tmp:
    cpp = Path(tmp) / "test.cpp"
    cpp.write_text(code)
    binary = Path(tmp) / "test"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("Reader idle TTF and SD lifecycle, input, heap, failure, and lookahead guards passed")
