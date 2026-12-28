// EEGO A4 panel driver, whole sequences (Newt audit n° 5). Built by
// test/scripts/test_a4_display_sequence.py against the SDK's A4 driver as the A4 build
// patches it, with the SDK's own recording bus plus an ordered event log. It replays wake,
// text pages, an anti-aliased reader page, a menu, back to text, the menu's Text page, a
// four-gray screen, the idle power-off, a BUSY line that stays low or never asserts, and deep
// sleep, then checks the controller rules on the whole command stream. A correct trace does
// not prove the picture on the glass: that stays a device check.
#include <esp_heap_caps.h>

#include <cassert>
#include <cstdio>
#include <vector>

#include "driver/Uc8279cA4Driver.h"

namespace freeink {
extern unsigned vcomRecords, sampleIndex, failAt, saves;
extern bool saveOk;
}  // namespace freeink

namespace {

using namespace freeink;

constexpr int WAIT = 0x100;  // EpdBus::waitActiveLow() in the event log
constexpr uint8_t PANEL_SETTING = 0x00, POWER_OFF = 0x02, POWER_ON = 0x04, DEEP_SLEEP = 0x07, DTM1 = 0x10,
                  REFRESH = 0x12, DTM2 = 0x13, LUT_VCOM = 0x20, VCOM_DC = 0x82;

int failures = 0;
void fail(const char* rule, size_t at) {
  std::fprintf(stderr, "A4 sequence rule broken at event %zu: %s\n", at, rule);
  ++failures;
}

// The controller rules the sequence must keep, whatever the screen shows:
// - a refresh needs the panel powered (POWER_ON since the last POWER_OFF);
// - after a controller init (PANEL_SETTING, which follows a reset) a waveform table
//   and the VCOM value are sent again before the first refresh;
// - refresh, power-on and power-off are waited out before the next command;
// - deep sleep only with the rails off.
void checkRules(const std::vector<int>& events) {
  bool powered = false, needLut = false, needVcom = false;
  int waitingFor = -1;
  for (size_t i = 0; i < events.size(); ++i) {
    const int e = events[i];
    if (e == WAIT) {
      waitingFor = -1;
      continue;
    }
    if (waitingFor >= 0) fail(waitingFor == REFRESH ? "refresh not waited out" : "power change not waited out", i);
    switch (e) {
      case PANEL_SETTING:
        needLut = needVcom = true;
        break;
      case LUT_VCOM:
        needLut = false;
        break;
      case VCOM_DC:
        needVcom = false;
        break;
      case POWER_ON:
        powered = true;
        waitingFor = POWER_ON;
        break;
      case POWER_OFF:
        powered = false;
        waitingFor = POWER_OFF;
        break;
      case REFRESH:
        if (!powered) fail("refresh with the panel off", i);
        if (needLut) fail("refresh without a waveform table after init", i);
        if (needVcom) fail("refresh without VCOM after init", i);
        waitingFor = REFRESH;
        break;
      case DEEP_SLEEP:
        if (powered) fail("deep sleep with the rails on", i);
        break;
      default:
        break;
    }
  }
}

}  // namespace

int main(int, char**) {
  constexpr size_t bytes = 768 / 8 * 552;
  EpdBus bus;
  auto& driver = uc8279cA4Driver();
  std::vector<uint8_t> text(bytes), menu(bytes, 0xff), lsb(bytes, 0), msb(bytes, 0);
  for (size_t i = 0; i < bytes; ++i) text[i] = static_cast<uint8_t>(i * 29);
  for (size_t i = 0; i < bytes; i += 7) lsb[i] = msb[i] = 0x24;

  // Wake and two text pages.
  driver.begin(bus);
  driver.setReaderRefresh(true);
  driver.display(bus, text.data(), nullptr, RefreshMode::Full, false);
  for (auto& b : text) b ^= 0x0f;
  driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);

  // An anti-aliased reader page (Gray3: base stashed, masks, one gray refresh).
  const unsigned beforeGray = bus.refreshes;
  driver.beginGrayscale(bus, text.data(), GrayscaleMode::Overlay, RefreshMode::Fast, false);
  driver.writeGrayscalePlaneStrip(bus, GrayPlane::Lsb, lsb.data(), 0, 552);
  driver.writeGrayscalePlaneStrip(bus, GrayPlane::Msb, msb.data(), 0, 552);
  driver.displayGray(bus, text.data(), false, nullptr, false);
  driver.cleanupGrayscaleBuffers(bus, text.data());
  assert(bus.refreshes > beforeGray && "the gray page reached the panel");

  // The reader menu, a window update in it, then back to the text.
  driver.setReaderRefresh(false);
  menu[300] = 0x00;
  driver.display(bus, menu.data(), nullptr, RefreshMode::Fast, false);
  menu[4000] = 0x0f;
  driver.displayWindow(bus, menu.data(), nullptr, 0, 40, 768, 8, false);
  driver.setReaderRefresh(true);
  for (auto& b : text) b ^= 0xf0;
  driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);

  // The Text page of the reading menu: a menu screen whose sample has greys, then the button
  // focus moving below it. One gray refresh each, of the lines alone, idle power-off included.
  constexpr uint16_t LINES = 201;  // panel columns before it show the sample
  std::vector<uint8_t> sample(bytes, 0);
  for (size_t i = 0; i < bytes; ++i) {
    if (i % 96 < LINES / 8) sample[i] = 0x24;
  }
  driver.setReaderRefresh(false);
  driver.display(bus, menu.data(), nullptr, RefreshMode::Fast, false);
  assert(!driver.canUpdateGrayscaleWindow() && "no greys on the panel yet: the page is drawn whole");
  driver.copyGrayscaleLsb(bus, sample.data());
  driver.copyGrayscaleMsb(bus, sample.data());
  driver.displayGray(bus, menu.data(), false, nullptr, false);
  driver.cleanupGrayscaleBuffers(bus, menu.data());
  for (int press = 0; press < 3; ++press) {
    fakeMillis() += 600;
    driver.controllerIdle(bus);
    for (size_t i = 0; i < bytes; ++i) {
      if (i % 96 > LINES / 8 && i / 96 >= 20u + press && i / 96 < 40u + press) menu[i] ^= 0xff;
    }
    assert(driver.canUpdateGrayscaleWindow());
    const unsigned refreshes = bus.refreshes;
    assert(driver.displayGrayscaleWindow(bus, menu.data(), LINES, 0, 768 - LINES, 552));
    assert(bus.refreshes == refreshes + 1);
    bool lines = false;
    for (size_t i = 0; i < bytes; ++i) {
      const bool driven = bus.oldAtRefresh[i] || bus.newAtRefresh[i];
      assert((!driven || i % 96 >= LINES / 8) && "the sample is not driven");
      lines |= driven;
    }
    assert(lines && "the focus reached the panel");
  }

  // A four-gray screen (absolute planes): stock's pre-clear, then the gray refresh,
  // then the old plane re-seeded white and the rails off.
  driver.setReaderRefresh(false);
  driver.beginGrayscale(bus, nullptr, GrayscaleMode::Absolute, RefreshMode::Full, false);
  driver.copyGrayscaleLsb(bus, lsb.data());
  driver.copyGrayscaleMsb(bus, msb.data());
  driver.displayGray(bus, nullptr, false, nullptr, false);
  assert(!bus.oldPlane.empty() && "four-gray screen re-seeds the old plane");
  for (const uint8_t b : bus.oldPlane) assert(b == 0xff && "four-gray screen re-seeds the old plane white");

  // Back to text after the gray screen, then the 500 ms idle power-off.
  driver.setReaderRefresh(true);
  driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);
  const unsigned offs = bus.powerOffs;
  fakeMillis() += 600;
  driver.controllerIdle(bus);
  assert(bus.powerOffs == offs + 1 && "idle panel powered off after 500 ms");
  driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);

  // BUSY never releases, then never asserts: every wait is bounded by the bus timeout
  // and the driver goes on; one wait per refresh, no retry loop.
  for (const auto result : {EpdBus::WaitResult::Stuck, EpdBus::WaitResult::Missing}) {
    bus.result = result;
    bus.duration = 5000;
    const unsigned waits = bus.busyWaits, refreshes = bus.refreshes;
    for (auto& b : text) b ^= 0x33;
    driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);
    assert(bus.refreshes == refreshes + 1);
    assert(bus.busyWaits - waits <= 2 && "a stuck BUSY is waited out once per command, not retried");
  }
  bus.result = EpdBus::WaitResult::Complete;
  bus.duration = 0;
  for (auto& b : text) b ^= 0x55;
  driver.display(bus, text.data(), nullptr, RefreshMode::Fast, false);

  // Sleep.
  driver.deepSleep(bus);
  assert(bus.deepSleeps == 1);

  checkRules(bus.events);
  assert(bus.events.size() > 40);
  if (failures) return 1;
  std::printf("PASS: A4 display sequence, %zu bus events\n", bus.events.size());
  return 0;
}
