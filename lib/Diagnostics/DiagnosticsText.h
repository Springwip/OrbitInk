#pragma once

#include <cstddef>
#include <cstdint>

// Pure text helpers of the OrbitInk diagnostics journal: no storage, no allocation, no
// locks, so they run unchanged in native tests.
namespace diag {

enum class Category : uint8_t { Boot, System, Display, Vcom, Sync, Network, Power, Reader, Perf, Count };

// Four-letter code written in the journal and used by the report's counters.
const char* categoryCode(Category category);

// Category of a log line from its origin tag (`LOG_ERR("BookOrbit", ...)`) and message.
// A message that mentions VCOM is filed under VCOM whatever its origin.
Category categorize(const char* origin, const char* message);

// Splits a formatted log line "[ms] [LVL] [ORIGIN] message\n" in place. Returns false
// when the line does not have that shape; the pointers then stay untouched.
struct ParsedLine {
  const char* level = nullptr;  // "ERR", "INF" or "DBG" (not null-terminated)
  const char* origin = nullptr;
  size_t originLength = 0;
  const char* message = nullptr;
};
bool parseLine(const char* line, size_t length, ParsedLine& out);

// Copies `line` (length `length`) into `out` (`capacity` bytes) so it carries no personal data:
// URLs keep only their scheme, e-mail addresses, IPv4 and MAC addresses, 32-digit book
// hashes, the device id suffix and the values of ssid=/user=/host=/name=/url= become
// placeholders, as do the Wi-Fi and server names the journal writes without a key (GitHub's
// stay readable), and user file paths keep only their extension. Lines of origins that
// print credentials or network names (WCS, OPS, KOAuth) keep only their text before the
// first ':'. Returns the copied length; `out` is null-terminated and the copy never exceeds
// `capacity - 1` bytes (a cut line keeps its final newline).
size_t sanitizeLine(const char* origin, size_t originLength, const char* line, size_t length, char* out,
                    size_t capacity);

}  // namespace diag
