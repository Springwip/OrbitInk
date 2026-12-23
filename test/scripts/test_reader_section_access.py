#!/usr/bin/env python3
"""Execute the reader's chapter-access code with a render lock and a chapter that can vanish.

Covers the bookmark toggle and the page QR code (the render task can replace the chapter
before the lock is taken), and what a page or a background layout that cannot be read does
to the chapter cache. The simulator's render mutex is recursive, so only a test like this
one catches a lock taken twice, which would freeze a reader.
"""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()


def block(text, signature):
    """The text from signature to the brace closing the first one it opens."""
    start = text.index(signature)
    end, depth = text.index("{", start) + 1, 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


bookmark = block(block(source, "void EpubReaderActivity::onReaderMenuBookmarkAction("),
                 "case EpubReaderMenuAction::BOOKMARK_TOGGLE: {")
qr = block(block(source, "void EpubReaderActivity::onReaderMenuShareAction("),
           "case EpubReaderMenuAction::DISPLAY_QR: {")
page_failure = block(block(source, "bool EpubReaderActivity::drawLoadedPage("),
                     "if (pageLoadRetryCount <= MAX_PAGE_LOAD_RETRIES) {")
build_failure = block(block(source, "bool EpubReaderActivity::advanceBackgroundSectionBuild("), "if (!built) {")

harness = r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#define LOG_ERR(...) ((void)0)

bool locked = false;
bool chapterReplaced = false;  // the render task drops the chapter while the lock is awaited
struct Reader;
void dropChapter(Reader&);
struct RenderLock {
  bool owns = true;
  explicit RenderLock(Reader& reader) {
    assert(!locked && "the device mutex is not recursive");
    locked = true;
    if (chapterReplaced) dropChapter(reader);
  }
  ~RenderLock() { unlock(); }
  void unlock() {
    if (owns) locked = false;
    owns = false;
  }
};

enum { TAG_PageLine };
struct TextBlock {
  uint16_t wordCount() const { return 2; }
  const char* wordText(int i) const { return i ? "world" : "hello"; }
};
struct PageElement {
  int getTag() const { return TAG_PageLine; }
};
struct PageLine : PageElement {
  std::shared_ptr<TextBlock> block = std::make_shared<TextBlock>();
  const std::shared_ptr<TextBlock>& getBlock() const { return block; }
};
struct Page {
  std::vector<std::shared_ptr<PageLine>> elements{std::make_shared<PageLine>()};
};
struct Section {
  int currentPage = 7;
  uint16_t pageCount = 20;
  bool readError = false, lowMemory = false;
  static inline int cleared = 0;
  std::unique_ptr<Page> loadPage(int) const {
    assert(locked);
    return std::make_unique<Page>();
  }
  std::optional<uint16_t> getParagraphIndexForPage(uint16_t) const {
    assert(locked);
    return 3;
  }
  int estimatedTotalPages() const {
    assert(locked);
    return pageCount;
  }
  void abandonBuild() {}
  void clearCache() const { ++cleared; }
  bool lastBuildLayoutAbortedForLowMemory() const { return lowMemory; }
  bool lastBuildStoppedByReadError() const { return readError; }
};
struct TocItem { std::string title = "Chapter"; };
struct Epub {
  int getTocIndexForSpineIndex(int) const { return 0; }
  TocItem getTocItem(int) const { return {}; }
};
struct Bookmark {};
struct BookmarkStore {
  enum class AddResult { Added, LimitReached, Failed };
  std::vector<Bookmark> bookmarks;
  bool hasBookmarkForPage(uint16_t, float, int) const { return false; }
  void removeBookmarkForPage(uint16_t, float, int) {}
  AddResult addBookmark(uint16_t, float, int, const char*, uint16_t, const char*) {
    bookmarks.emplace_back();
    return AddResult::Added;
  }
  const std::vector<Bookmark>& getBookmarks() const { return bookmarks; }
} BOOKMARKS;
constexpr size_t BOOKMARK_SNIPPET_MAX = 32;
void buildBookmarkSnippet(const Page&, char* out, size_t size) { std::snprintf(out, size, "hello"); }
enum class BookmarkFeedbackType { None, Added, Removed, LimitReached, Unavailable };
unsigned long millis() { return 1; }
struct ActivityResult {};
struct QrDisplayActivity {
  QrDisplayActivity(int, int, const std::string& text) { assert(text == "hello world"); }
};
enum class EpubReaderMenuAction { BOOKMARK_TOGGLE, DISPLAY_QR };

struct Reader {
  static constexpr int MAX_PAGE_LOAD_RETRIES = 3;
  std::unique_ptr<Section> section = std::make_unique<Section>();
  std::unique_ptr<Epub> epub = std::make_unique<Epub>();
  int renderer = 0, mappedInput = 0, currentSpineIndex = 1, nextPageNumber = 0, pageLoadRetryCount = 0;
  bool activeFootnotePreview = false, pendingBookmarkFeedback = false, automaticPageTurnActive = false;
  bool partialRebuildStartFailed = false, partialRebuildAbortedForLowMemory = false;
  unsigned long bookmarkFeedbackShowTime = 0;
  BookmarkFeedbackType bookmarkFeedbackType = BookmarkFeedbackType::None;
  int updates = 0, minted = 0, opened = 0;
  void requestUpdate() { ++updates; }
  void openReaderMenu() {}
  void pauseReadingPaceTimer(const char*) {}
  void showPendingSyncSaveError() {}
  void recordBookmarkPosition(const Bookmark&) {
    RenderLock lock(*this);
    ++minted;
  }
  template <typename Handler>
  void startActivityForResult(std::unique_ptr<QrDisplayActivity>, Handler&&) {
    assert(!locked);
    ++opened;
  }
  void run(const EpubReaderMenuAction action, const bool returnToReaderMenu = false) {
    switch (action) {
@BOOKMARK@
@QR@
    }
    assert(!locked);
  }
  // The page could not be read: false when the reader reopens the chapter, true once it gives up.
  bool pageUnreadable() {
    pageLoadRetryCount++;
    @PAGE_FAILURE@
    return true;
  }
  bool backgroundBuild(const bool built) {
    @BUILD_FAILURE@
    return true;
  }
};
void dropChapter(Reader& reader) { reader.section.reset(); }

int main() {
  Reader reader;
  reader.run(EpubReaderMenuAction::BOOKMARK_TOGGLE);
  assert(BOOKMARKS.bookmarks.size() == 1 && reader.minted == 1);
  assert(reader.bookmarkFeedbackType == BookmarkFeedbackType::Added);
  reader.run(EpubReaderMenuAction::DISPLAY_QR);
  assert(reader.opened == 1);

  // The render task dropped the chapter while either action waited for the lock.
  chapterReplaced = true;
  Reader replaced;
  replaced.run(EpubReaderMenuAction::BOOKMARK_TOGGLE);
  assert(BOOKMARKS.bookmarks.size() == 1 && replaced.minted == 0);
  Reader replacedForQr;
  replacedForQr.run(EpubReaderMenuAction::DISPLAY_QR);
  assert(replacedForQr.opened == 0 && replacedForQr.updates == 1);
  chapterReplaced = false;

  // An unreadable page: the first failure keeps the cache, the next ones clear it, and each
  // comes back to the page being read.
  Reader page;
  assert(!page.pageUnreadable());
  assert(!page.section && Section::cleared == 0 && page.nextPageNumber == 7 && page.updates == 1);
  for (int retry = 1; retry <= 2; ++retry) {
    page.section = std::make_unique<Section>();
    assert(!page.pageUnreadable() && Section::cleared == retry && page.nextPageNumber == 7);
  }
  page.section = std::make_unique<Section>();
  assert(page.pageUnreadable() && Section::cleared == 2);

  // A background layout stopped by a read error leaves the page and the pages laid out alone,
  // and is not started again on every tick.
  Reader background;
  background.section->readError = true;
  assert(!background.backgroundBuild(false));
  assert(background.section && background.partialRebuildStartFailed && background.updates == 0);
  // Stopped by its content, or with no page to show, the chapter is opened again.
  Reader malformed;
  assert(!malformed.backgroundBuild(false) && !malformed.section && malformed.updates == 1);
  Reader empty;
  empty.section->readError = true;
  empty.section->pageCount = 0;
  assert(!empty.backgroundBuild(false) && !empty.section);
}
"""
for name, value in (("@BOOKMARK@", bookmark), ("@QR@", qr), ("@PAGE_FAILURE@", page_failure),
                    ("@BUILD_FAILURE@", build_failure)):
    harness = harness.replace(name, value)

with tempfile.TemporaryDirectory(prefix="orbitink-reader-section-") as tmp:
    test_source = Path(tmp) / "test.cpp"
    executable = Path(tmp) / "test"
    test_source.write_text(harness)
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter",
                    "-fsanitize=address,undefined", str(test_source), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)

print("PASS: chapter reads hold the render lock once; unreadable pages and layouts keep the cache")
