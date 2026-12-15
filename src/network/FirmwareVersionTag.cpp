#include "FirmwareVersionTag.h"

#include <cstring>

namespace version_tag {

// TAG is defined in src/util/BuildInfo.cpp, the one file the build scripts give the
// version macro to; sameAsRunning() reads it, which keeps it in the image.

void Scanner::feed(const uint8_t* data, const size_t len) {
  constexpr size_t PREFIX_LEN = sizeof(PREFIX) - 1;
  constexpr size_t MARKER_LEN = sizeof(DATA_LAYOUT_MARKER) - 1;
  for (size_t i = 0; i < len && !(complete && layoutFound); ++i) {
    const char c = static_cast<char>(data[i]);
    if (!layoutFound) {
      if (c == DATA_LAYOUT_MARKER[layoutMatched]) {
        layoutFound = ++layoutMatched == MARKER_LEN;
      } else {
        layoutMatched = c == DATA_LAYOUT_MARKER[0] ? 1 : 0;
      }
    }
    if (complete) continue;
    if (capturing) {
      if (c == ';') {
        captured[length] = '\0';
        complete = length > 0;
        capturing = false;
        length = 0;
      } else if (length < MAX_VERSION && static_cast<unsigned char>(c) >= 0x20 &&
                 static_cast<unsigned char>(c) < 0x7f) {
        captured[length++] = c;
      } else {
        capturing = false;  // not a tag after all
        length = 0;
      }
      continue;
    }
    if (c == PREFIX[matched]) {
      if (++matched == PREFIX_LEN) {
        capturing = true;
        matched = 0;
      }
    } else {
      matched = c == PREFIX[0] ? 1 : 0;
    }
  }
}

bool Scanner::sameAsRunning() const {
  constexpr size_t PREFIX_LEN = sizeof(PREFIX) - 1;
  const char* running = TAG + PREFIX_LEN;
  const size_t runningLen = strlen(running) - 1;  // without ';'
  return complete && strlen(captured) == runningLen && strncmp(captured, running, runningLen) == 0;
}

}  // namespace version_tag
