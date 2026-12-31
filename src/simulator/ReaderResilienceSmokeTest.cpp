#ifdef SIMULATOR
#include "ReaderResilienceSmokeTest.h"

#include <Epub.h>
#include <Logging.h>
#include <StoragePaths.h>
#include <dirent.h>
#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "activities/ActivityManager.h"
#include "activities/reader/EpubReaderActivity.h"

extern ActivityManager activityManager;
extern GfxRenderer renderer;

// T-KEEP: what must bring the reader back to the same words, and card errors that must not
// look like the end of the book. The fixture (run_simulator_smoke_test.py --reader-resilience)
// holds a long text chapter, a chapter of pictures alone, and a chapter of notes.
struct ReaderResilienceSmokeTest {
  static constexpr int TEXT_SPINE = 1;
  static constexpr int PICTURE_SPINE = 2;

  static inline int failures = 0;
  static inline int expectedPage = -1;

  static void check(const bool ok, const std::string& what) {
    LOG_INF("SMOKE", "T-KEEP %s: %s", ok ? "ok" : "FAILED", what.c_str());
    if (!ok) ++failures;
  }

  static EpubReaderActivity& reader() {
    if (!activityManager.isCurrentActivityNamed("EpubReader")) {
      LOG_ERR("SMOKE", "T-KEEP: the reader is not on screen");
      std::_Exit(2);
    }
    return *static_cast<EpubReaderActivity*>(activityManager.simulatorCurrentActivity());
  }

  static void settle() {
    activityManager.requestUpdateAndWait();
    for (int i = 0; i < 4000; ++i) {
      {
        RenderLock lock;
        if (!reader().section || !reader().section->isBuilding()) break;
      }
      reader().loop();
    }
    activityManager.requestUpdateAndWait();
  }

  static void open(const int spine, const int page) {
    {
      RenderLock lock;
      reader().section.reset();
      reader().currentSpineIndex = spine;
      reader().nextPageNumber = page;
      reader().pendingPageJump.reset();
    }
    settle();
  }

  static void turn(const bool forward) {
    reader().pageTurn(forward, "smoke");
    settle();
  }

  static int page() {
    RenderLock lock;
    return reader().section ? reader().section->currentPage : -1;
  }

  static uint32_t offset() {
    RenderLock lock;
    return reader()
        .section->getVisibleTextOffsetForPage(static_cast<uint16_t>(reader().section->currentPage))
        .value_or(UINT32_MAX);
  }

  static bool holds(const uint32_t words) {
    RenderLock lock;
    const auto& section = *reader().section;
    const auto next = static_cast<uint16_t>(section.currentPage + 1);
    return section.getVisibleTextOffsetForPage(section.currentPage).value_or(UINT32_MAX) <= words &&
           (next >= section.pageCount || section.getVisibleTextOffsetForPage(next).value_or(0) > words);
  }

  static void reopen() {
    const std::string path = reader().epub->getPath();
    activityManager.goHome();
    activityManager.loop();
    activityManager.goToReader(path, true);
    activityManager.loop();
    settle();
  }

  static void rotate(const uint8_t orientation) {
    reader().applyOrientation(orientation);
    settle();
  }

  static void setFontSize(const uint8_t size) {
    SETTINGS.readerFontPointSize = size;
    reader().reindexCurrentSection();
    settle();
  }

  // Rotations and font sizes there and back, again and again, without a page turn: the first
  // word of the page the reader chose must still be the first word of the page shown.
  static void keepsThePlaceAcrossRelayouts() {
    open(TEXT_SPINE, 0);
    for (const int start : {5, 9}) {
      while (page() < start) turn(true);
      const int chosen = page();
      const uint32_t words = offset();
      const uint8_t orientation = SETTINGS.orientation;
      const uint8_t size = SETTINGS.readerFontPointSize;
      for (int i = 0; i < 6; ++i) {
        rotate(orientation == CrossPointSettings::PORTRAIT ? CrossPointSettings::LANDSCAPE_CW
                                                           : CrossPointSettings::PORTRAIT);
        rotate(orientation);
      }
      check(page() == chosen && offset() == words,
            "six rotations and back: page " + std::to_string(chosen) + " -> " + std::to_string(page()));
      open(TEXT_SPINE, chosen);
      for (int i = 0; i < 6; ++i) {
        setFontSize(size == 16 ? 12 : 16);
        setFontSize(size);
      }
      check(page() == chosen && offset() == words,
            "six font sizes and back: page " + std::to_string(chosen) + " -> " + std::to_string(page()));

      // Turning a page makes that page the new place.
      rotate(orientation == CrossPointSettings::PORTRAIT ? CrossPointSettings::LANDSCAPE_CW
                                                         : CrossPointSettings::PORTRAIT);
      turn(true);
      const uint32_t next = offset();
      rotate(orientation);
      check(holds(next), "a page turned between two rotations is kept: " + std::to_string(next) + " is on page " +
                             std::to_string(page()));

      // Sleep restarts the reader: the place must survive it halfway through a rotation too.
      open(TEXT_SPINE, chosen);
      rotate(orientation == CrossPointSettings::PORTRAIT ? CrossPointSettings::LANDSCAPE_CW
                                                         : CrossPointSettings::PORTRAIT);
      reopen();
      rotate(orientation);
      check(page() == chosen && offset() == words,
            "rotation, reopening, rotation back: page " + std::to_string(chosen) + " -> " + std::to_string(page()));
    }
  }

  // A link followed, the text resized in the note, then Back.
  static void returnsFromALinkAfterAFontChange() {
    open(TEXT_SPINE, 0);
    while (page() < 9) turn(true);
    const uint32_t words = offset();
    const uint8_t size = SETTINGS.readerFontPointSize;
    for (const bool preview : {true, false}) {
      reader().navigateToHref("chapter4.xhtml#note", true, preview);
      settle();
      check(reader().currentSpineIndex != TEXT_SPINE, "the link opens the note");
      if (preview) {
        SETTINGS.readerFontPointSize = size == 16 ? 12 : 16;
        reader().reindexCurrentSection();  // Leaves the preview by itself.
      } else {
        setFontSize(size);
        reader().restoreSavedPosition();
      }
      settle();
      RenderLock lock;
      const auto& section = *reader().section;
      const auto target = section.getPageForVisibleTextOffset(words);
      check(reader().currentSpineIndex == TEXT_SPINE && target && section.currentPage == *target,
            std::string(preview ? "note preview" : "note") + ", font changed, back: page " +
                std::to_string(section.currentPage) + ", the words are on page " +
                std::to_string(target ? *target : -1));
    }
  }

  // A setting changed in the menu, then a jump inside the same chapter before it is laid out.
  static void jumpsWinOverARelayout() {
    open(TEXT_SPINE, 9);
    {
      RenderLock lock;
      reader().prepareCurrentSectionForRelayout();
      reader().section.reset();
    }
    reader().jumpToPercent(0);
    {
      RenderLock lock;
      reader().currentSpineIndex = TEXT_SPINE;
      reader().pendingSpineProgress = 0.0f;
    }
    settle();
    check(page() == 0, "a jump after a layout change goes to its target: page " + std::to_string(page()));
  }

  static int openFiles() {
    int count = 0;
    DIR* fds = opendir("/proc/self/fd");
    while (fds && readdir(fds)) ++count;
    if (fds) closedir(fds);
    return count;
  }

  // Forward and back through every chapter, again and again: a reader opened for a week must
  // hold no more memory and no more files than after its first pass.
  static void aLongSessionStaysTheSame() {
    size_t heap = 0;
    int files = 0;
    int turns = 0;
    for (int pass = 0; pass < 4; ++pass) {
      open(0, 0);
      const int start = turns;
      const int last = reader().epub->getSpineItemsCount() - 1;
      for (; reader().currentSpineIndex < last && turns - start < 400; ++turns) turn(true);
      for (int back = turns - start; back > 0; --back, ++turns) turn(false);
      check(reader().currentSpineIndex == 0 && page() == 0,
            "as many pages back as forward, pass " + std::to_string(pass) + ": spine " +
                std::to_string(reader().currentSpineIndex) + " page " + std::to_string(page()));
      const size_t used = mallinfo2().uordblks;
      if (pass == 1) {
        heap = used;
        files = openFiles();
      } else if (pass > 1) {
        check(used <= heap + 16 * 1024 && openFiles() <= files,
              std::to_string(turns) + " pages turned: heap " + std::to_string(heap) + " -> " + std::to_string(used) +
                  " bytes, open files " + std::to_string(files) + " -> " + std::to_string(openFiles()));
      }
    }
  }

  // A folder where the new layout has to be written: every attempt fails, as on a bad card.
  static int blockChapterWrites() {
    int blocked = 0;
    std::vector<std::filesystem::path> chapters;
    for (const auto& entry : std::filesystem::recursive_directory_iterator("fs_" ORBITINK_DATA_DIR)) {
      const auto name = entry.path().filename().string();
      if (entry.path().string().find("/layout/") != std::string::npos && name.starts_with(std::to_string(TEXT_SPINE)) &&
          name.ends_with(".bin"))
        chapters.push_back(entry.path());
    }
    for (const auto& chapter : chapters)
      blocked += std::filesystem::create_directories(chapter.string() + ".tmp/kept") ? 1 : 0;
    return blocked;
  }

  static int indexDescriptor() {
    int found = -1;
    DIR* fds = opendir("/proc/self/fd");
    while (dirent* entry = fds ? readdir(fds) : nullptr) {
      char target[512] = {};
      const std::string link = std::string("/proc/self/fd/") + entry->d_name;
      if (readlink(link.c_str(), target, sizeof(target) - 1) > 0 && std::string(target).ends_with("/book.bin")) {
        found = std::atoi(entry->d_name);
      }
    }
    if (fds) closedir(fds);
    return found;
  }

  // The open book index stops reading, as after a card error: seeks and the size still work.
  static bool failIndexReads() {
    const int fd = indexDescriptor();
    if (fd < 0) return false;
    const int broken = ::open(("/proc/self/fd/" + std::to_string(fd)).c_str(), O_WRONLY);
    const bool replaced = broken >= 0 && dup2(broken, fd) == fd;
    if (broken >= 0) ::close(broken);
    return replaced;
  }

  static void aCardErrorIsNotTheEndOfTheBook() {
    open(TEXT_SPINE, 3);
    const int spines = reader().epub->getSpineItemsCount();
    {
      RenderLock lock;
      check(failIndexReads(), "the book index stops reading");
      reader().epub->getTocItem(0);
    }
    const bool ended = reader().updateEndOfBookState();
    settle();
    check(!ended && reader().currentSpineIndex == TEXT_SPINE && page() == 3 && !reader().endOfBookOptions,
          "a card error keeps the page: spine " + std::to_string(reader().currentSpineIndex) + " page " +
              std::to_string(page()));
    check(reader().epub->getSpineItemsCount() == spines, "the book keeps its chapters");
    turn(true);
    check(reader().currentSpineIndex == TEXT_SPINE && page() == 4, "the next page still turns");
  }

  static bool tick() {
    if (!std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_RESILIENCE")) return false;
    const char* book = std::getenv("ORBITINK_SIMULATOR_SMOKE_BOOK");
    static unsigned phase = 0;
    switch (phase++) {
      case 0:
        activityManager.goToReader(book, true);
        break;
      case 1:
        settle();
        keepsThePlaceAcrossRelayouts();
        returnsFromALinkAfterAFontChange();
        jumpsWinOverARelayout();
        aLongSessionStaysTheSame();
        // Pictures alone hold no words: their pages all start at the same text offset.
        open(PICTURE_SPINE, 0);
        while (page() < 3 && reader().currentSpineIndex == PICTURE_SPINE) turn(true);
        expectedPage = page();
        activityManager.goHome();
        break;
      case 2:
        activityManager.requestUpdateAndWait();
        activityManager.goToReader(book, true);
        break;
      case 3:
        settle();
        check(expectedPage == 3 && reader().currentSpineIndex == PICTURE_SPINE && page() == expectedPage,
              "a picture page reopens: page " + std::to_string(expectedPage) + " -> " + std::to_string(page()));
        aCardErrorIsNotTheEndOfTheBook();
        // Copied over the book by a computer: no upload path of the firmware sees it.
        activityManager.goHome();
        break;
      case 4: {
        activityManager.requestUpdateAndWait();
        std::error_code error;
        std::filesystem::copy_file(std::getenv("ORBITINK_SIMULATOR_SMOKE_READER_RESILIENCE"), std::string("fs_") + book,
                                   std::filesystem::copy_options::overwrite_existing, error);
        check(!error, "the next edition replaces the book");
        activityManager.goToReader(book, true);
        break;
      }
      case 5:
        settle();
        check(reader().epub->getSpineItemsCount() == 7,
              "a replaced book is indexed again: " + std::to_string(reader().epub->getSpineItemsCount()) +
                  " chapters of 7");
        check(reader().currentSpineIndex == TEXT_SPINE && page() == 4,
              "the place is kept in the next edition: page " + std::to_string(page()));
        // The chapter laid out only up to the page read, then the reader closed.
        {
          RenderLock lock;
          reader().section->clearCache();
          reader().section.reset();
          reader().currentSpineIndex = TEXT_SPINE;
          reader().nextPageNumber = 3;
        }
        activityManager.requestUpdateAndWait();
        activityManager.goHome();
        break;
      case 6:
        activityManager.requestUpdateAndWait();
        check(blockChapterWrites() > 0, "the chapter cannot be laid out again");
        SETTINGS.indexingMethod = CrossPointSettings::INDEXING_FULL_SECTION;
        activityManager.goToReader(book, true);
        break;
      case 7:
        activityManager.requestUpdateAndWait();
        check(page() == 3, "the pages already laid out stay readable: page " + std::to_string(page()));
        if (failures > 0) std::_Exit(2);
        LOG_INF("SMOKE", "Simulator smoke test passed: reader resilience");
        std::_Exit(0);
    }
    return true;
  }
};

bool tickReaderResilienceSmokeTest() { return ReaderResilienceSmokeTest::tick(); }
#endif
