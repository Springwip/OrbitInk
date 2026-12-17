#ifdef SIMULATOR

#include "SimulatorTextInput.h"

#include <Arduino.h>
#include <HalGPIO.h>
#include <Logging.h>

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace simulator_text_input {
namespace {
struct Entry {
  unsigned long atMs;
  std::string value;
};

std::vector<Entry>& entries() {
  static std::vector<Entry> list;
  static bool parsed = false;
  if (parsed) return list;
  parsed = true;
  const char* script = std::getenv("CROSSPOINT_SIM_INPUT_SCRIPT");
  if (!script) return list;
  const std::string spec(script);
  size_t start = 0;
  while (start < spec.size()) {
    const size_t end = spec.find(';', start);
    const std::string item = spec.substr(start, end == std::string::npos ? std::string::npos : end - start);
    const size_t first = item.find(':');
    if (first != std::string::npos && item.compare(first + 1, 5, "TEXT:") == 0) {
      list.push_back({std::strtoul(item.substr(0, first).c_str(), nullptr, 10), item.substr(first + 6)});
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
  std::stable_sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return a.atMs < b.atMs; });
  return list;
}
}  // namespace

bool takeDue(std::string& out) {
  auto& list = entries();
  // Text items move with the rest of the script when the host froze (simulator package step 14).
  if (list.empty() || list.front().atMs + simulatorInputScriptShiftMs() > millis()) return false;
  out = std::move(list.front().value);
  list.erase(list.begin());
  // The value is test data (an account name or a server address), never a real secret.
  LOG_INF("SIMINPUT", "Scripted text entry (%u characters)", static_cast<unsigned>(out.size()));
  return true;
}

}  // namespace simulator_text_input

#endif
