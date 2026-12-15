// beta.3 n° 27 (3): the Metalio E-Ink 4 Plus frontlight stays under its ceiling
// (FrontlightConfig::maxPermille = 100, SDK patch 0002) at every brightness and warmth, the
// dimmest level stays lit, and a board without a ceiling still reaches full duty. Built
// against the SDK's FrontlightManager.cpp by test/scripts/test_frontlight_ceiling.py.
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
}  // namespace

int main() {
  BoardConfig::ACTIVE = BoardConfig::METALIO_EINK4_PLUS;
  const auto& fl = BoardConfig::ACTIVE.frontlight;
  assert(fl.maxPermille == 100 && fl.pwmResolutionBits == 10 && fl.activeHigh);
  const uint32_t full = (1u << fl.pwmResolutionBits) - 1u;
  const uint32_t ceiling = (full * fl.maxPermille + 500u) / 1000u;

  FrontlightManager light;
  light.begin();
  uint32_t brightest = 0;
  for (const unsigned warmth : {0u, 37u, 50u, 100u}) {
    light.setColorTemperature(warmth);
    uint32_t previous = 0;
    for (unsigned percent = 1; percent <= 100; ++percent) {
      light.setBrightness(percent);
      const uint32_t total = lit();
      assert(total >= 1 && total <= ceiling);  // lit, and never above the maker's cap
      assert(total >= previous);               // the slider still only goes up
      previous = total;
    }
    brightest = previous;
  }
  assert(brightest == ceiling);  // 100 % is the ceiling itself

  // A board without a ceiling (same light, maxPermille 0) still reaches full duty.
  BoardConfig::ACTIVE.frontlight.maxPermille = 0;
  FrontlightManager uncapped;
  uncapped.begin();
  uncapped.setColorTemperature(0);
  uncapped.setBrightness(100);
  assert(lit() == full);
  printf("Metalio 4 Plus frontlight ceiling %u/%u kept at every level: PASS\n", static_cast<unsigned>(ceiling),
         static_cast<unsigned>(full));
  return 0;
}
