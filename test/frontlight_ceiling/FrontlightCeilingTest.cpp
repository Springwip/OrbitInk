// beta.3 n° 27 (3): each LED string of the Metalio E-Ink 4 Plus frontlight stays under the
// maker's ceiling (10 % of full duty) at every brightness and warmth, and the dimmest level
// stays lit. Built against the SDK's FrontlightManager.cpp by
// test/scripts/test_frontlight_ceiling.py.
#include <Arduino.h>
#include <BoardConfig.h>
#include <FrontlightManager.h>

#include <cassert>
#include <cstdio>

namespace {
uint32_t lit() {
  uint32_t total = 0;
  for (const uint32_t duty : ledcDuty) total += duty;
  return total;
}
uint32_t brightestString() {
  uint32_t highest = 0;
  for (const uint32_t duty : ledcDuty) highest = duty > highest ? duty : highest;
  return highest;
}
}  // namespace

int main() {
  BoardConfig::ACTIVE = BoardConfig::METALIO_EINK4_PLUS;
  const auto& fl = BoardConfig::ACTIVE.frontlight;
  assert(fl.pwmResolutionBits == 10 && fl.activeHigh);
  const uint32_t full = (1u << fl.pwmResolutionBits) - 1u;
  const uint32_t ceiling = full / 10u;

  FrontlightManager light;
  light.begin();
  for (const unsigned warmth : {0u, 37u, 50u, 100u}) {
    light.setColorTemperature(warmth);
    uint32_t previous = 0;
    for (unsigned percent = 1; percent <= 100; ++percent) {
      light.setBrightness(percent);
      const uint32_t total = lit();
      assert(total >= 1 && brightestString() <= ceiling);  // lit, and never above the maker's cap
      assert(total >= previous);                           // the slider still only goes up
      previous = total;
    }
    assert(brightestString() == ceiling);  // 100 % is the ceiling itself
  }
  printf("Metalio 4 Plus frontlight ceiling %u/%u kept at every level: PASS\n", static_cast<unsigned>(ceiling),
         static_cast<unsigned>(full));
  return 0;
}
