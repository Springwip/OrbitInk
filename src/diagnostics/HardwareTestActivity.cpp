#include "diagnostics/HardwareTestActivity.h"

#if ORBITINK_HW_TEST

#include <HalClock.h>
#include <HalDeviceInfo.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <ScalableBuiltins.h>
#include <fontIds.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <iterator>

#include "CrossPointSettings.h"
#include "StoragePaths.h"
#include "components/OrbitInkTokens.h"
#include "components/UiAppHelpers.h"
#include "diagnostics/Trace.h"

#ifndef SIMULATOR
#include <I2cBusLock.h>
#include <Imu.h>
#include <Wire.h>
#include <esp_cpu.h>
#if FREEINK_DEVICE_METALIO_EINK4_PLUS
// EPDiy keeps them in its private headers.
extern "C" void epd_lcd_get_timing(int* average, int* minimum, int* maximum);
extern "C" int epd_lcd_get_scan_time_us(void);
#endif
#include <nvs.h>
#endif

namespace {

enum Test {
  Grays,
  Margins,
  Ghosting,
  Refreshes,
  Touch,
  Keys,
  Light,
  Sensors,
  Bus,
  Card,
  FlashWrites,
  Psram,
  Memory,
  Whites,
  GreySteps,
  Reference,
  Processor
};
constexpr const char* TITLES[] = {"1  16 grays",
                                  "2  Visible margins",
                                  "3  Ghosting",
                                  "4  Refresh times",
                                  "5  Touch",
                                  "6  Keys",
                                  "7  Front light",
                                  "8  Sensors, clock, battery",
                                  "9  I2C devices",
                                  "10  SD card",
                                  "11  Flash writes during refreshes",
                                  "12  PSRAM during refreshes",
                                  "13  Memory",
                                  "14  White over time",
                                  "15  Grey steps",
                                  "16  Reference chart",
                                  "17  Processor and stack watch"};
constexpr const char* MENU_TITLE = "Hardware tests";
constexpr const char* MENU_HINT = "Home key: back to the list, then to OrbitInk";
constexpr const char* MARGIN_HINT[] = {"On each side, note the smallest", "number whose line is visible."};
constexpr int TEST_COUNT = std::size(TITLES);

// The pushes that draw each grey from white, nullptr for the usual ones.
void setGreyPushes(const uint8_t (*pushes)[3]) {
#ifndef SIMULATOR
  display.setGray16Levels(pushes);
#else
  (void)pushes;
#endif
}

constexpr MappedInputManager::Button BUTTONS[] = {
    MappedInputManager::Button::Up,    MappedInputManager::Button::Down, MappedInputManager::Button::Confirm,
    MappedInputManager::Button::Power, MappedInputManager::Button::Left, MappedInputManager::Button::Right};
constexpr const char* BUTTON_NAMES[] = {"Up", "Down", "Confirm", "Power", "Previous page", "Next page"};
constexpr int HOME_KEY = std::size(BUTTONS);  // its count comes after those of the buttons

struct LightStep {
  uint8_t brightness, warmth;
};
constexpr LightStep LIGHT_STEPS[] = {{0, 0},    {1, 0},     {5, 0},    {25, 0},  {50, 0}, {100, 0},
                                     {100, 50}, {100, 100}, {25, 100}, {1, 100}, {0, 0}};

struct Times {
  uint32_t minimum = UINT32_MAX, maximum = 0, total = 0, count = 0;
  void add(uint32_t value) {
    minimum = std::min(minimum, value);
    maximum = std::max(maximum, value);
    total += value;
    ++count;
  }
  unsigned long average() const { return count ? total / count : 0; }
};

void checkerboard(const GfxRenderer& renderer, int cell, int phase) {
  renderer.clearScreen();
  for (int y = 0; y < renderer.getScreenHeight(); y += cell) {
    for (int x = ((y / cell + phase) % 2) * cell; x < renderer.getScreenWidth(); x += 2 * cell) {
      renderer.fillRect(x, y, cell, cell, true);
    }
  }
}

}  // namespace

void HardwareTestActivity::onEnter() {
  Activity::onEnter();
  SETTINGS.diagTrace = 1;
  SETTINGS.diagTraceMinutes = Trace::DURATION_COUNT - 1;
  Trace::applySettings();
  readBus();
  requestUpdate();
}

bool HardwareTestActivity::handleHomeGesture() {
  if (test_ == NONE) return false;
  if (test_ == Keys && keyCount_[HOME_KEY] == 0) {
    ++keyCount_[HOME_KEY];
    LOG_INF("HWT", "key Home");
    pollTest();
    requestUpdate();
    return true;
  }
  test_ = NONE;
  requestUpdate();
  return true;
}

void HardwareTestActivity::line(const char* format, ...) {
  if (lineCount_ >= LINES) return;
  va_list args;
  va_start(args, format);
  vsnprintf(lines_[lineCount_], sizeof(lines_[0]), format, args);
  va_end(args);
  LOG_INF("HWT", "%s", lines_[lineCount_]);
  ++lineCount_;
}

bool HardwareTestActivity::preventAutoSleep() { return test_ != NONE; }

void HardwareTestActivity::open(const int test) {
  {
    RenderLock lock(*this);
    test_ = test;
    step_ = 0;
    touchX_ = touchY_ = -1;
    lineCount_ = 0;
    std::fill(std::begin(keyCount_), std::end(keyCount_), 0);
    LOG_INF("HWT", "test %s", TITLES[test]);
    switch (test) {
      case Refreshes:
        measureRefreshes();
        break;
      case Card:
        measureCard();
        break;
      case FlashWrites:
        measureFlashDuringRefresh();
        break;
      case Psram:
        measurePsram();
        break;
      case Processor:
        measureProcessor();
        break;
      case Bus:
        readBus();
        break;
      case Memory:
        readMemory();
        break;
      default:
        break;
    }
  }
  lastPollMs_ = 0;
  requestUpdate();
}

void HardwareTestActivity::nextStep() {
  {
    RenderLock lock(*this);
    ++step_;
  }
  if (test_ == Light) lastPollMs_ = 0;
  requestUpdate();
}

void HardwareTestActivity::menuLoop(const bool tapped, const int y) {
  const int row = renderer.getScreenHeight() / (TEST_COUNT + 2);
  if (tapped && y >= row && y < row * (TEST_COUNT + 1)) {
    selected_ = y / row - 1;
    open(selected_);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    open(selected_);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    selected_ = (selected_ + 1) % TEST_COUNT;
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    selected_ = (selected_ + TEST_COUNT - 1) % TEST_COUNT;
    requestUpdate();
  }
}

void HardwareTestActivity::loop() {
  int x = 0, y = 0;
  const bool tapped = mappedInput.wasScreenTapped(x, y);
  if (test_ == NONE) {
    menuLoop(tapped, y);
    return;
  }
  if (test_ == Touch) {
    if (!tapped) return;
    {
      RenderLock lock(*this);
      touchX_ = x;
      touchY_ = y;
    }
    LOG_INF("HWT", "touch %d %d", x, y);
    requestUpdate();
    return;
  }
  if (test_ == Keys) {
    for (int i = 0; i < HOME_KEY; ++i) {
      if (!mappedInput.wasReleased(BUTTONS[i])) continue;
      ++keyCount_[i];
      LOG_INF("HWT", "key %s", BUTTON_NAMES[i]);
      lastPollMs_ = 0;
    }
  } else if (tapped || mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    nextStep();
    return;
  }
  // Values that move: sensors every two seconds, the others once per change.
  if (lastPollMs_ == 0 || (test_ == Sensors && millis() - lastPollMs_ > 2000)) {
    lastPollMs_ = std::max(1ul, static_cast<unsigned long>(millis()));
    pollTest();
  }
}

void HardwareTestActivity::pollTest() {
  if (test_ != Sensors && test_ != Keys && test_ != Light) return;
  {
    RenderLock lock(*this);
    lineCount_ = 0;
    if (test_ == Sensors) {
      readSensors();
    } else if (test_ == Keys) {
      for (int i = 0; i < HOME_KEY; ++i) line("%s: %lu", BUTTON_NAMES[i], static_cast<unsigned long>(keyCount_[i]));
      line("Home: %lu (a second press leaves)", static_cast<unsigned long>(keyCount_[HOME_KEY]));
    } else {
      const LightStep& light = LIGHT_STEPS[step_ % std::size(LIGHT_STEPS)];
      Frontlight.setWarmth(light.warmth);
      Frontlight.setBrightness(light.brightness);
      Frontlight.setOn(light.brightness > 0);
      line("Brightness %u %%, warmth %u %%", light.brightness, light.warmth);
      line("Tap for the next step.");
    }
  }
  requestUpdate();
}

void HardwareTestActivity::render(RenderLock&&) {
  renderer.clearScreen();
  auto refresh = HalDisplay::FAST_REFRESH;
  switch (test_) {
    case NONE:
      setGreyPushes(nullptr);
      drawMenu();
      break;
    case Grays:
      drawGrays();
      refresh = HalDisplay::FULL_REFRESH;
      break;
    case Margins:
      drawMargins();
      refresh = HalDisplay::FULL_REFRESH;
      break;
    case Ghosting:
      drawGhosting();
      if (step_ % 12 == 0 || step_ % 12 == 11) refresh = HalDisplay::FULL_REFRESH;
      break;
    case GreySteps:
      drawGreySteps();
      return;
    case Whites:
      drawWhites();
      return;
    case Reference:
      drawReference();
      return;
    case Touch:
      drawTouch();
      break;
    default:
      drawLines(TITLES[test_]);
      break;
  }
  renderer.displayBuffer(refresh);
}

void HardwareTestActivity::drawMenu() {
  const int row = renderer.getScreenHeight() / (TEST_COUNT + 2);
  renderer.drawText(UI_12_FONT_ID, 30, row / 4, MENU_TITLE);
  for (int i = 0; i < TEST_COUNT; ++i) {
    const int top = row * (i + 1);
    if (i == selected_) renderer.fillRect(0, top, renderer.getScreenWidth(), row, true);
    renderer.drawText(UI_12_FONT_ID, 30, top + row / 4, TITLES[i], i != selected_);
  }
  renderer.drawText(UI_10_FONT_ID, 30, row * (TEST_COUNT + 1) + row / 4, MENU_HINT);
}

// Steps: the 16 levels as bars, then as wide bands beside their neighbours.
void HardwareTestActivity::drawGrays() {
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  constexpr int LEVELS = 16;
  const bool grid = step_ % 2;
  for (int level = 0; level < LEVELS; ++level) {
    const int columns = grid ? 4 : 1;
    const int cellWidth = grid ? width / columns : width - 140;
    const int cellHeight = height * columns / LEVELS;
    const int left = grid ? (level % columns) * cellWidth : 120;
    const int top = (level / columns) * cellHeight;
    renderer.toneSurface(left, top, cellWidth, cellHeight, level * ToneLayer::kFull);
    if (grid) continue;
    char label[4];
    snprintf(label, sizeof(label), "%d", level);
    renderer.drawText(UI_12_FONT_ID, 40, top + cellHeight / 4, label);
  }
}

// A one-pixel frame every four pixels from each edge, longer and numbered every twenty.
void HardwareTestActivity::drawMargins() {
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  for (int inset = 0; inset <= 40; inset += 4) {
    const int length = inset % 20 == 0 ? 160 : 80;
    const int h = width / 2 - 250 + inset * 10, v = height / 2 - 300 + inset * 14;
    renderer.drawLine(h, inset, h + length / 2, inset);
    renderer.drawLine(h, height - 1 - inset, h + length / 2, height - 1 - inset);
    renderer.drawLine(inset, v, inset, v + length / 2);
    renderer.drawLine(width - 1 - inset, v, width - 1 - inset, v + length / 2);
    char label[4];
    snprintf(label, sizeof(label), "%d", inset);
    renderer.drawText(UI_10_FONT_ID, h, 60, label);
    renderer.drawText(UI_10_FONT_ID, h, height - 100, label);
    renderer.drawText(UI_10_FONT_ID, 60, v, label);
    renderer.drawText(UI_10_FONT_ID, width - 110, v, label);
  }
  renderer.drawText(UI_12_FONT_ID, 130, height - 300, MARGIN_HINT[0]);
  renderer.drawText(UI_12_FONT_ID, 130, height - 240, MARGIN_HINT[1]);
}

// Step 0: a clean pattern. Steps 1 to 9: fast changes. 10: white, fast. 11: white, full.
void HardwareTestActivity::drawGhosting() {
  const int step = step_ % 12;
  if (step < 10) checkerboard(renderer, 96, step);
  char label[48];
  snprintf(label, sizeof(label),
           step < 10    ? "Step %d / 11"
           : step == 10 ? "Step %d: fast white, photo"
                        : "Step %d: full white, photo",
           step);
  renderer.fillRect(0, 0, renderer.getScreenWidth(), 60, false);
  renderer.drawText(UI_10_FONT_ID, 30, 12, label);
}

// Four rows of four greys, white first. Step 1: drawn from white with 0 to 15 pushes towards
// black. Step 2: the 16 levels as the interface draws them, from white too.
void HardwareTestActivity::drawGreySteps() {
  const bool usual = step_ % 2;
  if (usual) {
    setGreyPushes(nullptr);
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
  } else {
    uint8_t pushes[16][3];
    for (uint8_t ink = 0; ink < 16; ++ink) {
      pushes[ink][0] = ink;
      pushes[ink][1] = 0;
      pushes[ink][2] = 16;
    }
    // White: two pushes for a pixel that stays black, two for one that stays white.
    pushes[0][0] = pushes[0][1] = 2;
    pushes[0][2] = 0;
    setGreyPushes(pushes);
  }
  const int cellWidth = renderer.getScreenWidth() / 4, cellHeight = renderer.getScreenHeight() / 4;
  for (int ink = 0; ink < 16; ++ink)
    renderer.toneSurface(ink % 4 * cellWidth, ink / 4 * cellHeight, cellWidth, cellHeight, ink * ToneLayer::kFull);
  renderer.drawText(UI_12_FONT_ID, 40, 40, usual ? "2" : "1");
  renderer.displayBuffer(usual ? HalDisplay::FAST_REFRESH : HalDisplay::FULL_REFRESH);
}

// A clean page, the same after many fast changes, then a clean one again.
void HardwareTestActivity::drawWhites() {
  constexpr int CHANGES = 60;
  const bool worn = step_ % 2;
  const auto page = [&](const char* title, const bool black) {
    renderer.clearScreen();
    renderer.drawText(UI_12_FONT_ID, 40, 40, title);
    for (int y = 120; y < 260; y += 50) renderer.drawText(UI_10_FONT_ID, black ? 40 : 64, y, "Small text on white");
    if (black) renderer.fillRect(40, 300, renderer.getScreenWidth() - 80, 460, true);
  };
  for (int i = 1; worn && i < CHANGES; ++i) {
    page("Wait", i % 2 == 0);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    display.waitRefreshComplete();
  }
  char title[40];
  snprintf(title, sizeof(title), worn ? "After %d changes, photo" : "Clean, photo, then tap", CHANGES);
  page(title, true);
  renderer.displayBuffer(worn ? HalDisplay::FAST_REFRESH : HalDisplay::FULL_REFRESH);
}

// Everything the interface and a page are made of, for a photo beside a printed one. Step 1:
// drawn by a complete refresh. Step 2: by a fast one from white, as a new screen is.
void HardwareTestActivity::drawReference() {
  ensureScalableBuiltinFamily(renderer, 1);  // Bitter
  const bool fast = step_ % 2;
  if (fast) {
    renderer.displayBuffer(HalDisplay::FULL_REFRESH);
    display.waitRefreshComplete();
  }
  constexpr int LEFT = 30, LEVELS = 16;
  const int width = renderer.getScreenWidth() - 2 * LEFT;
  int y = 24;
  renderer.drawText(UI_12_FONT_ID, LEFT, y, fast ? "2  Fast refresh" : "1  Complete refresh");

  // The 16 levels, white first, then every tone between them.
  y += 56;
  const int cell = width / (LEVELS / 2);
  for (int level = 0; level < LEVELS; ++level) {
    const int x = LEFT + level % 8 * cell, top = y + level / 8 * 110;
    renderer.toneSurface(x, top, cell, 80, level * ToneLayer::kFull);
    renderer.drawRect(x, top, cell, 80);
    char label[4];
    snprintf(label, sizeof(label), "%d", level);
    renderer.drawText(SMALL_FONT_ID, x + 4, top + 82, label);
  }
  y += 230;
  ToneLayer::Fade fade;
  fade.x0 = LEFT;
  fade.x1 = LEFT + width;
  fade.via = 15 * ToneLayer::kFull / 2;
  fade.to = 15 * ToneLayer::kFull;
  fade.viaPercent = 50;
  renderer.toneSurface(LEFT, y, width, 60, fade);

  // The three backgrounds of the interface, with its two inks and its rule.
  y += 80;
  constexpr int SURFACES[] = {OrbitInkTokens::kSurfaceLight, OrbitInkTokens::kSurface, OrbitInkTokens::kSurfaceDeep};
  constexpr const char* SURFACE_NAMES[] = {"Light", "Normal", "Deep"};
  for (int i = 0; i < 3; ++i) {
    const int x = LEFT + i * (width / 3), w = width / 3 - 12;
    renderer.toneSurface(x, y, w, 110, SURFACES[i], OrbitInkTokens::kSurfaceRadius);
    renderer.drawText(UI_10_FONT_ID, x + 12, y + 8, SURFACE_NAMES[i]);
    renderer.drawText(UI_10_FONT_ID, x + 12, y + 54, "Quiet");
    renderer.toneInk(x + 12, y + 54, w - 24, 44, OrbitInkTokens::kToneQuiet);
    renderer.drawLine(x + 12, y + 102, x + w - 12, y + 102);
    renderer.toneInk(x + 12, y + 102, w - 24, 1, OrbitInkTokens::kToneRule);
  }

  // Icons, then lines of 1 to 4 pixels and checkerboards of 1, 2 and 4.
  y += 126;
  drawLucideIcon(renderer, ORBITINK_ICON(search), LEFT, y);
  drawLucideIcon(renderer, ORBITINK_ICON(library), LEFT + 46, y);
  drawLucideIcon(renderer, ORBITINK_ICON(book), LEFT, y + 44);
  drawLucideIcon(renderer, ORBITINK_ICON(more), LEFT + 46, y + 44);
  for (int line = 1; line <= 4; ++line) renderer.fillRect(LEFT + 100, y + line * 14, 200, line, true);
  for (int i = 0; i < 3; ++i) {
    const int size = 1 << i, x0 = LEFT + 330 + i * 100;
    for (int dy = 0; dy < 80; dy += size)
      for (int dx = dy / size % 2 * size; dx < 80; dx += 2 * size) renderer.fillRect(x0 + dx, y + dy, size, size, true);
  }

  // Page text, interface text, and white on black.
  y += 96;
  for (const int font : {SMALL_FONT_ID, UI_10_FONT_ID, UI_12_FONT_ID, BITTER_10_FONT_ID, BITTER_12_FONT_ID,
                         BITTER_14_FONT_ID, BITTER_16_FONT_ID}) {
    renderer.drawText(font, LEFT, y, "Hamburg 0123 Il1 rn m");
    y += renderer.getLineHeight(font) + 4;
  }
  renderer.fillRect(LEFT, y, width, 70, true);
  renderer.drawText(UI_12_FONT_ID, LEFT + 12, y + 14, "White on black", false);

  // Wide enough for a light meter or a phone held close: black, the middle level, paper.
  y += 90;
  const int patch = width / 3, tall = renderer.getScreenHeight() - y - 30;
  renderer.fillRect(LEFT, y, patch, tall, true);
  renderer.toneSurface(LEFT + patch, y, patch, tall, 8 * ToneLayer::kFull);
  renderer.drawRect(LEFT, y, width, tall);
  renderer.displayBuffer(fast ? HalDisplay::FAST_REFRESH : HalDisplay::FULL_REFRESH);
}

void HardwareTestActivity::drawTouch() {
  const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
  constexpr int MARGIN = 60, ARM = 30;
  for (const int x : {MARGIN, width / 2, width - MARGIN}) {
    for (const int y : {MARGIN, height / 2, height - MARGIN}) {
      renderer.drawLine(x - ARM, y, x + ARM, y);
      renderer.drawLine(x, y - ARM, x, y + ARM);
    }
  }
  char label[32] = "Tap each cross";
  if (touchX_ >= 0) {
    snprintf(label, sizeof(label), "x %d  y %d", touchX_, touchY_);
    renderer.fillRect(touchX_ - 6, touchY_ - 6, 12, 12, true);
  }
  renderer.drawText(UI_12_FONT_ID, width / 4, height / 4, label);
}

void HardwareTestActivity::drawLines(const char* title) {
  const int step = renderer.getLineHeight(UI_12_FONT_ID) + 16;
  renderer.drawText(UI_12_FONT_ID, 30, 30, title);
  for (int i = 0; i < lineCount_; ++i) renderer.drawText(UI_10_FONT_ID, 30, 30 + step * (i + 2), lines_[i]);
}

void HardwareTestActivity::measureRefreshes() {
  HalPowerManager::Lock cpuLock;
  constexpr int RUNS = 5;
  const struct {
    const char* name;
    HalDisplay::RefreshMode mode;
    bool whole;
  } cases[] = {{"Full", HalDisplay::FULL_REFRESH, true},
               {"Half", HalDisplay::HALF_REFRESH, true},
               {"Fast, whole screen", HalDisplay::FAST_REFRESH, true},
               {"Fast, small area", HalDisplay::FAST_REFRESH, false}};
  int pattern = 0;  // never twice the same: an unchanged screen is not drawn
  for (const auto& test : cases) {
    Times times;
    for (int run = 0; run < RUNS; ++run) {
      checkerboard(renderer, 48, test.whole ? ++pattern : pattern);
      if (!test.whole) renderer.fillRect(96, 96, 192, 96, run % 2);
      const unsigned long start = millis();
      renderer.displayBuffer(test.mode);
      display.waitRefreshComplete();
      times.add(millis() - start);
    }
    line("%s: %lu / %lu / %lu ms", test.name, static_cast<unsigned long>(times.minimum), times.average(),
         static_cast<unsigned long>(times.maximum));
  }
  line("Lowest / average / highest of %d.", RUNS);
#if FREEINK_DEVICE_METALIO_EINK4_PLUS && !defined(SIMULATOR)
  // A phase is the scan of the panel and what comes before it: rows prepared in advance.
  int average = 0, minimum = 0, maximum = 0;
  epd_lcd_get_timing(&average, &minimum, &maximum);
  line("Phase of the last one: %d / %d / %d us, scan %d us", minimum, average, maximum, epd_lcd_get_scan_time_us());
#endif
}

void HardwareTestActivity::measureCard() {
  HalPowerManager::Lock cpuLock;
  constexpr size_t CHUNK = 32 * 1024, FILE_BYTES = 16 * 1024 * 1024;
  constexpr char PATH[] = ORBITINK_DATA_DIR "/diagnostics/hwtest.tmp";
  auto buffer = makePsramByteBufferNoThrow(CHUNK);
  if (!buffer || !Storage.ready() || !Storage.ensureDirectoryExists(ORBITINK_DATA_DIR "/diagnostics")) {
    line("No card or no memory.");
    return;
  }
  const auto word = [](size_t index) { return static_cast<uint32_t>(index * 2654435761u) ^ 0x5bd1e995u; };
  uint32_t* words = reinterpret_cast<uint32_t*>(buffer.get());
  constexpr size_t WORDS = CHUNK / sizeof(uint32_t);
  Times writes, reads;
  size_t errors = 0, done = 0;
  HalFile file = Storage.open(PATH, O_WRONLY | O_CREAT | O_TRUNC);
  for (; file && done < FILE_BYTES; done += CHUNK) {
    for (size_t i = 0; i < WORDS; ++i) words[i] = word(done / 4 + i);
    const unsigned long start = micros();
    if (file.write(buffer.get(), CHUNK) != CHUNK) break;
    writes.add(micros() - start);
  }
  file.close();
  if (done != FILE_BYTES) line("Write stopped at %lu KB.", static_cast<unsigned long>(done / 1024));
  file = Storage.open(PATH, O_RDONLY);
  for (size_t at = 0; file && at < done; at += CHUNK) {
    const unsigned long start = micros();
    if (file.read(buffer.get(), CHUNK) != static_cast<int>(CHUNK)) {
      line("Read stopped at %lu KB.", static_cast<unsigned long>(at / 1024));
      break;
    }
    reads.add(micros() - start);
    for (size_t i = 0; i < WORDS; ++i) errors += words[i] != word(at / 4 + i);
  }
  file.close();
  Storage.remove(PATH);
  const auto speed = [](const Times& t) {
    return static_cast<unsigned long>(t.total ? t.count * (CHUNK / 1024) * 1000000ull / t.total : 0);
  };
  line("Write: %lu KB/s, slowest 32 KB %lu ms", speed(writes), static_cast<unsigned long>(writes.maximum / 1000));
  line("Read: %lu KB/s, slowest 32 KB %lu ms", speed(reads), static_cast<unsigned long>(reads.maximum / 1000));
  line("Wrong words: %lu of %lu", static_cast<unsigned long>(errors), static_cast<unsigned long>(done / 4));
}

// Settings saved while the screen changes: each write must wait for the end of the waveform.
void HardwareTestActivity::measureFlashDuringRefresh() {
#ifndef SIMULATOR
  HalPowerManager::Lock cpuLock;
  nvs_handle_t handle;
  if (nvs_open("hwtest", NVS_READWRITE, &handle) != ESP_OK) {
    line("NVS did not open.");
    return;
  }
  constexpr int RUNS = 10;
  Times times;
  int failed = 0;
  for (int run = 0; run < RUNS; ++run) {
    checkerboard(renderer, 48, run);
    renderer.displayBufferAsync(HalDisplay::FAST_REFRESH);
    delay(100 + run * 20);  // inside the waveform, at a different place each time
    const unsigned long start = millis();
    if (nvs_set_u32(handle, "run", millis()) != ESP_OK || nvs_commit(handle) != ESP_OK) ++failed;
    times.add(millis() - start);
    display.waitRefreshComplete();
  }
  nvs_erase_all(handle);
  nvs_commit(handle);
  nvs_close(handle);
  line("%d writes, %d failed", RUNS, failed);
  line("Write and wait: %lu / %lu / %lu ms", static_cast<unsigned long>(times.minimum), times.average(),
       static_cast<unsigned long>(times.maximum));
  line("The log must show no \"line stream fault\".");
#endif
}

// Fills and rereads the largest free PSRAM block while the panel is fed from the same memory.
void HardwareTestActivity::measurePsram() {
  HalPowerManager::Lock cpuLock;
  constexpr size_t MARGIN = 2 * 1024 * 1024;  // left to the refreshes
  const size_t largest = HalDeviceInfo::capture().psramLargest;
  const size_t bytes = largest > 2 * MARGIN ? (largest - MARGIN) & ~size_t{3} : 0;
  auto block = makePsramByteBufferNoThrow(bytes);
  if (!bytes || !block) {
    line("No PSRAM block to test.");
    return;
  }
  uint32_t* words = reinterpret_cast<uint32_t*>(block.get());
  const size_t count = bytes / 4;
  constexpr int PASSES = 4;
  size_t errors = 0;
  const unsigned long start = millis();
  for (int pass = 0; pass < PASSES; ++pass) {
    const uint32_t seed = pass % 2 ? 0xffffffffu : 0u;
    checkerboard(renderer, 48, pass);
    renderer.displayBufferAsync(HalDisplay::FULL_REFRESH);
    for (size_t i = 0; i < count; ++i) words[i] = static_cast<uint32_t>(i * 2654435761u) ^ seed;
    for (size_t i = 0; i < count; ++i) errors += words[i] != (static_cast<uint32_t>(i * 2654435761u) ^ seed);
    display.waitRefreshComplete();
    delay(1);
  }
  line("%lu KB, %d passes, %lu ms", static_cast<unsigned long>(bytes / 1024), PASSES, millis() - start);
  line("Wrong words: %lu", static_cast<unsigned long>(errors));
  line("The log must show no \"line stream fault\".");
}

// What FreeRTOS's watch on the end of each stack costs. It is taken off for one loop at a time,
// and the next task switch puts it back: the firmware keeps it.
void HardwareTestActivity::measureProcessor() {
#ifdef SIMULATOR
  line("Not measured on the simulator.");
#else
  HalPowerManager::Lock cpuLock;
  constexpr size_t WORDS = 2048;
  constexpr int ROUNDS = 20;
  auto internal = makeInternalByteBufferNoThrow(WORDS * 4);
  auto psram = makePsramByteBufferNoThrow(WORDS * 4);
  if (!internal || !psram) {
    line("No memory for the test.");
    return;
  }
  const auto count = [](volatile uint32_t* words) {
    uint32_t sum = 1;
    for (int round = 0; round < ROUNDS; ++round) {
      for (size_t i = 0; i < WORDS; ++i) sum = sum * 1664525u + words[i];
    }
    words[0] = sum;
  };
  const auto store = [](volatile uint32_t* words) {
    for (int round = 0; round < ROUNDS; ++round) {
      for (size_t i = 0; i < WORDS; ++i) words[i] = static_cast<uint32_t>(i);
    }
  };
  const auto cycles = [](const auto& work, volatile uint32_t* words, const bool watched) {
    uint32_t best = UINT32_MAX;
    for (int i = 0; i < 5; ++i) {
      delay(1);  // the task switch sets the watch
      portDISABLE_INTERRUPTS();
      if (!watched) esp_cpu_clear_watchpoint(SOC_CPU_WATCHPOINTS_NUM - 1);
      const uint32_t start = esp_cpu_get_cycle_count();
      work(words);
      best = std::min<uint32_t>(best, esp_cpu_get_cycle_count() - start);
      portENABLE_INTERRUPTS();
    }
    delay(1);
    return best;
  };
  const auto compare = [&](const char* name, const auto& work, uint8_t* bytes) {
    auto* words = reinterpret_cast<volatile uint32_t*>(bytes);
    const uint32_t with = cycles(work, words, true);
    const uint32_t without = cycles(work, words, false);
    line("%s: %lu cycles, %lu without (x %.2f)", name, static_cast<unsigned long>(with),
         static_cast<unsigned long>(without), static_cast<double>(with) / static_cast<double>(without));
  };
  compare("Reads, internal", count, internal.get());
  compare("Writes, internal", store, internal.get());
  compare("Reads, PSRAM", count, psram.get());
  compare("Writes, PSRAM", store, psram.get());
#if CONFIG_ESP_SYSTEM_HW_STACK_GUARD
  line("The chip's own stack guard is on as well.");
#endif
#endif
}

void HardwareTestActivity::readSensors() {
#ifndef SIMULATOR
  static Imu imu;
  Imu::Sample sample{};
  if (!imu.present()) imu.begin();
  if (imu.present() && imu.read(sample)) {
    line("Acceleration: x %.2f  y %.2f  z %.2f g", static_cast<double>(sample.ax), static_cast<double>(sample.ay),
         static_cast<double>(sample.az));
  } else {
    line("Acceleration: %s", imu.present() ? "no sample" : "sensor absent");
  }
#endif
  uint16_t year = 0;
  uint8_t month = 0, day = 0, hour = 0, minute = 0;
  if (halClock.getDateTime(year, month, day, hour, minute)) {
    line("Clock (UTC): %04u-%02u-%02u %02u:%02u", year, month, day, hour, minute);
  } else {
    line("Clock: no valid time");
  }
#ifndef SIMULATOR
  HalPowerManager::BatteryDiagnostics battery;
  if (powerManager.getBatteryDiagnostics(battery)) {
    line("Battery: %u %%%s, %u mV%s, charging %s", battery.soc, battery.socKnown ? "" : " (?)", battery.millivolts,
         battery.millivoltsKnown ? "" : " (?)",
         !battery.chargingKnown ? "?"
         : battery.charging     ? "yes"
                                : "no");
  } else {
    line("Battery: no answer");
  }
#endif
}

void HardwareTestActivity::readBus() {
  lineCount_ = 0;
#ifndef SIMULATOR
  // SY7636A and CX2271 are the other parts the maker fits on some readers. OrbitInk drives neither.
  constexpr struct {
    uint8_t address;
    const char* name;
  } PARTS[] = {{0x20, "TCA9555, keys and power"}, {0x38, "FT6336U, touch"},   {0x68, "TPS65185, screen power"},
               {0x62, "SY7636A, not supported"},  {0x55, "BQ27220, battery"}, {0x18, "CX2271, not supported"},
               {0x6B, "CX25601N, charger"},       {0x51, "PCF8563, clock"},   {0x19, "SC7A20H, motion"}};
  constexpr int TRIES = 50;
  for (const auto& part : PARTS) {
    int answers = 0;
    for (int i = 0; i < TRIES; ++i) {
      const freeink::I2cBusLock lock;
      Wire.beginTransmission(part.address);
      answers += Wire.endTransmission() == 0;
    }
    line("0x%02X %s: %d / %d", part.address, part.name, answers, TRIES);
  }
  line("The screen power part answers only while it is awake.");
#endif
}

void HardwareTestActivity::readMemory() {
  const auto info = HalDeviceInfo::capture();
  const auto kb = [](uint32_t bytes) { return static_cast<unsigned long>(bytes / 1024); };
  line("Internal: %lu KB free, largest %lu, lowest %lu", kb(info.internalFree), kb(info.internalLargest),
       kb(info.internalMinimum));
  line("PSRAM: %lu KB, %lu free, largest %lu", kb(info.psramTotal), kb(info.psramFree), kb(info.psramLargest));
  line("CPU: %u MHz, chip revision %u", info.cpuMHz, info.chipRevision);
  line("Flash: %lu KB", kb(info.flashBytes));
}

#endif  // ORBITINK_HW_TEST
