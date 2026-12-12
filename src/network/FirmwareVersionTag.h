#pragma once

#include <cstddef>
#include <cstdint>

// Version tag embedded once in every OrbitInk image, "ORBITINK-VERSION-V1:<version>;", so
// the firmware kept in the other OTA slot can say which version it is. The ESP app
// description cannot: with the prebuilt Arduino libraries it carries the framework's
// version and build date, not OrbitInk's. Images built before the tag existed have none.
namespace version_tag {

inline constexpr char PREFIX[] = "ORBITINK-VERSION-V1:";
inline constexpr size_t MAX_VERSION = 40;

// The running firmware's full tag.
extern const char TAG[];

// Feed every byte of an image in order; version() is the first tag's version, or "".
class Scanner {
 public:
  void feed(const uint8_t* data, size_t len);
  bool found() const { return complete; }
  const char* version() const { return complete ? captured : ""; }
  // True when the tag found names the version running now.
  bool sameAsRunning() const;

 private:
  char captured[MAX_VERSION + 1] = {0};
  size_t length = 0;
  size_t matched = 0;
  bool capturing = false;
  bool complete = false;
};

}  // namespace version_tag
