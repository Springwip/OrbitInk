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

// Present in every image that keeps its data in the single OrbitInk data folder (beta.3
// on): the scanner below compares against this very array, so the image always holds it.
// Older images never had it: installing one needs the old data layout first.
inline constexpr char DATA_LAYOUT_MARKER[] = "ORBITINK-DATA-LAYOUT-1";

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
  // True when the image holds DATA_LAYOUT_MARKER (it uses the single data folder).
  bool knowsDataFolder() const { return layoutFound; }

 private:
  char captured[MAX_VERSION + 1] = {0};
  size_t length = 0;
  size_t matched = 0;
  bool capturing = false;
  bool complete = false;
  size_t layoutMatched = 0;
  bool layoutFound = false;
};

}  // namespace version_tag
