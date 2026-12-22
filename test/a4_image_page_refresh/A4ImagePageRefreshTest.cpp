// The refreshes an illustrated EPUB page sends to the EEGO A4 panel. Built and run by
// test/scripts/test_a4_image_page_refresh.py, which explains what it proves.
#include <ImagePageRefresh.h>
#include <esp_heap_caps.h>

#include <cstdio>
#include <string>
#include <vector>

#include "driver/Uc8279cA4Driver.h"

namespace freeink {
extern unsigned vcomRecords, sampleIndex, failAt, saves;
extern bool saveOk;
}  // namespace freeink

namespace {

using namespace freeink;
using Plane = std::vector<uint8_t>;

constexpr size_t WIDTH_BYTES = 96, ROWS = 552, BYTES = WIDTH_BYTES * ROWS;
int failures = 0;

#define CHECK(condition)                                                   \
  do {                                                                     \
    if (!(condition)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

// A page: its B/W frame and its two gray masks (both: dark gray, MSB only: light gray).
struct Page {
  Plane bw = Plane(BYTES, 0xff), lsb = Plane(BYTES, 0), msb = Plane(BYTES, 0);
};

Page textPage(const unsigned seed) {
  Page page;
  for (size_t i = 0; i < BYTES; ++i) {
    if ((i / WIDTH_BYTES) % 24 < 14) {
      page.bw[i] = static_cast<uint8_t>((i * 37 + seed * 101) >> 2);
      page.msb[i] = page.lsb[i] = page.bw[i] & 0x11;
      page.bw[i] |= page.msb[i];
    }
  }
  return page;
}

bool inImage(const size_t byte) { return byte / WIDTH_BYTES >= 100 && byte / WIDTH_BYTES < 400; }

// Text around rows 100-400, which hold the four levels in vertical bands.
Page imagePage(const unsigned seed) {
  Page page = textPage(seed);
  for (size_t i = 0; i < BYTES; ++i) {
    if (!inImage(i)) continue;
    const unsigned level = (i + seed) % 4;  // 0 black, 1 dark, 2 light, 3 white
    page.bw[i] = level == 0 ? 0x00 : 0xff;
    page.msb[i] = level == 1 || level == 2 ? 0xff : 0;
    page.lsb[i] = level == 1 ? 0xff : 0;
  }
  return page;
}

// What the reader's renderer does with the frame buffer, on the real driver.
struct Panel {
  EpdBus bus;
  Uc8279cA4Driver& driver = uc8279cA4Driver();
  Plane fb = Plane(BYTES, 0xff);

  static RefreshMode mode(const HalDisplay::RefreshMode m) {
    return m == HalDisplay::FAST_REFRESH ? RefreshMode::Fast
                                         : (m == HalDisplay::HALF_REFRESH ? RefreshMode::Half : RefreshMode::Full);
  }
  void displayBuffer(const HalDisplay::RefreshMode m) { driver.display(bus, fb.data(), nullptr, mode(m), false); }
  bool displayBuffer(const HalDisplay::RefreshMode m, void (*work)(void*), void* ctx) {
    driver.setRefreshIdleHook(work, ctx);
    displayBuffer(m);
    return true;
  }
  void displayGrayscaleBase(const HalDisplay::RefreshMode m) {
    driver.beginGrayscale(bus, fb.data(), GrayscaleMode::Overlay, mode(m), false);
  }
  void grayPass(const Page& page) {
    driver.copyGrayscaleLsb(bus, page.lsb.data());
    driver.copyGrayscaleMsb(bus, page.msb.data());
    driver.displayGray(bus, fb.data(), false, nullptr, false);
    driver.cleanupGrayscaleBuffers(bus, fb.data());
  }
  void screen(const Page& page, const HalDisplay::RefreshMode m) {
    driver.setReaderRefresh(false);
    fb = page.bw;
    displayBuffer(m);
  }
  void text(const Page& page, const HalDisplay::RefreshMode m) {
    driver.setReaderRefresh(true);
    driver.setOverlayFullTone(false);
    fb = page.bw;
    displayGrayscaleBase(m);
    grayPass(page);
  }
  // The preview an image not decoded yet gets: the page with its image area empty.
  void placeholder(const Page& page) {
    driver.setReaderRefresh(true);
    driver.setOverlayFullTone(true);
    fb = page.bw;
    blankImage();
    displayBuffer(HalDisplay::FAST_REFRESH);
  }
  void blankImage() {
    for (size_t i = 0; i < BYTES; ++i)
      if (inImage(i)) fb[i] = 0xff;
  }
  void image(const Page& page, const ImagePageRefresh::Request& request) {
    driver.setReaderRefresh(true);
    driver.setOverlayFullTone(true);
    fb = page.bw;
    ImagePageRefresh::showBase(*this, request, [&] { blankImage(); }, [&] { fb = page.bw; }, [] {});
    if (request.gray) grayPass(page);
  }
};

// Frames the VCOM record of a waveform runs: every group's phases times its repeats.
unsigned frames(const Plane& vcom) {
  unsigned total = 0;
  for (size_t g = 0; g + 7 <= vcom.size(); g += 7) {
    unsigned group = 0;
    for (size_t k = 1; k <= 4; ++k) group += vcom[g + k] & 0x3f;
    total += group * (vcom[g + 5] ? vcom[g + 5] : 1);
  }
  return total;
}

// F fast (DU), C complete (GC), G gray transition, L light-gray finish.
char kind(const EpdBus::Refresh& refresh) {
  const unsigned n = frames(refresh.vcom);
  if (n == 6) return 'L';
  if (n == 32) return 'G';
  return refresh.black.size() > 3 && refresh.black[3] ? 'C' : 'F';
}

struct Trace {
  std::string kinds;
  unsigned frames = 0;
  size_t bytes = 0;
  std::vector<EpdBus::Refresh> refreshes;
};

template <typename Step>
Trace record(Panel& panel, const char* name, Step&& step) {
  panel.bus.log.clear();
  panel.bus.bytes = 0;
  step();
  Trace trace;
  for (const auto& refresh : panel.bus.log) {
    trace.kinds += kind(refresh);
    trace.frames += frames(refresh.vcom);
  }
  trace.bytes = panel.bus.bytes;
  trace.refreshes = panel.bus.log;
  std::printf("%-46s %-7s %u refreshes, %3u waveform frames, %4zu KB sent\n", name, trace.kinds.c_str(),
              static_cast<unsigned>(trace.kinds.size()), trace.frames, trace.bytes / 1024);
  return trace;
}

}  // namespace

int main(int, char**) {
  Panel panel;
  const Page home = textPage(1), library = textPage(2), text1 = textPage(3), text2 = textPage(4);
  const Page image1 = imagePage(0), image2 = imagePage(1);
  constexpr auto FAST = HalDisplay::FAST_REFRESH;
  constexpr auto HALF = HalDisplay::HALF_REFRESH;

  panel.driver.begin(panel.bus);
  CHECK(record(panel, "wake: first frame", [&] { panel.screen(home, HALF); }).kinds == "CC");
  CHECK(record(panel, "Home, clean", [&] { panel.screen(home, HALF); }).kinds == "C");
  CHECK(record(panel, "Library", [&] { panel.screen(library, FAST); }).kinds == "F");
  CHECK(record(panel, "book opens on text", [&] { panel.text(text1, HALF); }).kinds == "CG");
  CHECK(record(panel, "text page turn", [&] { panel.text(text2, FAST); }).kinds == "G");
  CHECK(record(panel, "text page, periodic clean", [&] { panel.text(text1, HALF); }).kinds == "GGG");

  ImagePageRefresh::Request gray;
  gray.gray = true;
  gray.cleanCoversImages = true;
  ImagePageRefresh::Request bw;
  bw.cleanCoversImages = true;
  auto cleanGray = gray, cleanBw = bw;
  cleanGray.cleanPending = cleanBw.cleanPending = true;

  const auto warm = record(panel, "image page, decoded", [&] { panel.image(image1, gray); });
  const auto after = record(panel, "text after the image page", [&] { panel.text(text1, HALF); });
  const auto cold = record(panel, "image page, not decoded yet", [&] {
    panel.placeholder(image1);
    panel.image(image1, gray);
  });
  const auto next = record(panel, "image page after an image page", [&] { panel.image(image2, gray); });
  const auto cleaned = record(panel, "image page, manual refresh", [&] { panel.image(image1, cleanGray); });
  const auto night = record(panel, "image page in B/W (night mode)", [&] { panel.image(image2, bw); });
  const auto nightClean = record(panel, "image page in B/W, manual refresh", [&] { panel.image(image1, cleanBw); });

  CHECK(after.kinds == "GGG");
  CHECK(warm.kinds == "CGL");
  CHECK(cold.kinds == "FCGL");
  CHECK(next.kinds == "CGL");
  CHECK(cleaned.kinds == "CGL");
  CHECK(night.kinds == "FF");
  CHECK(nightClean.kinds == "C");

  // What is left is exactly how the longer sequence ended: same base refresh, same gray
  // passes, same planes. Only the refreshes before it are gone.
  auto blankFirst = gray;
  blankFirst.cleanCoversImages = false;
  panel.text(text2, HALF);
  const auto before = record(panel, "  (blank first, as before)", [&] { panel.image(image1, blankFirst); });
  panel.text(text2, HALF);
  const auto now = record(panel, "  (now, same start)", [&] { panel.image(image1, gray); });
  CHECK(before.kinds == "FCGL" && now.kinds == "CGL");
  for (size_t i = 0; before.refreshes.size() == 4 && now.refreshes.size() == 3 && i < 3; ++i) {
    CHECK(now.refreshes[i].vcom == before.refreshes[i + 1].vcom);
    CHECK(now.refreshes[i].oldPlane == before.refreshes[i + 1].oldPlane);
    CHECK(now.refreshes[i].newPlane == before.refreshes[i + 1].newPlane);
  }

  // Drawing the gray planes during the base refresh changes nothing the panel receives. The
  // work runs once, while the complete refresh is running and before any gray one.
  struct Work {
    const EpdBus* bus;
    unsigned runs = 0;
    size_t refreshesAtRun = 0;
  } work{&panel.bus};
  auto overlapped = gray;
  overlapped.grayContext = &work;
  overlapped.grayWork = [](void* ctx) {
    auto* w = static_cast<Work*>(ctx);
    ++w->runs;
    w->refreshesAtRun = w->bus->log.size();
  };
  panel.text(text2, HALF);
  panel.bus.busyPollsPerRefresh = 1000;
  const auto overlap = record(panel, "  (gray planes drawn meanwhile)", [&] { panel.image(image1, overlapped); });
  panel.bus.busyPollsPerRefresh = 0;
  CHECK(work.runs == 1 && work.refreshesAtRun == 1);
  CHECK(overlap.kinds == now.kinds && overlap.bytes == now.bytes);
  for (size_t i = 0; overlap.refreshes.size() == now.refreshes.size() && i < now.refreshes.size(); ++i) {
    CHECK(overlap.refreshes[i].vcom == now.refreshes[i].vcom);
    CHECK(overlap.refreshes[i].oldPlane == now.refreshes[i].oldPlane);
    CHECK(overlap.refreshes[i].newPlane == now.refreshes[i].newPlane);
  }

  // No refresh repeats the frame the one before it left on the panel. (A complete refresh
  // flashes every pixel, so it is never a repeat; nor is a gray one after its base.)
  for (const auto* trace : {&warm, &cold, &next, &cleaned, &night, &nightClean}) {
    for (size_t i = 1; i < trace->refreshes.size(); ++i) {
      if (trace->kinds[i] == 'F') CHECK(trace->refreshes[i].newPlane != trace->refreshes[i - 1].newPlane);
    }
  }
  return failures ? 1 : 0;
}
