#include <gtest/gtest.h>

#include <string>

#include "network/FirmwareVersionTag.h"

// The running firmware's tag (src/util/BuildInfo.cpp in the firmware).
const char version_tag::TAG[] = "ORBITINK-VERSION-V1:0.1.0-beta.3;";

namespace {

// Feeds an image in chunks of `chunk` bytes, so tags split across reads are covered.
version_tag::Scanner scan(const std::string& image, size_t chunk) {
  version_tag::Scanner scanner;
  for (size_t at = 0; at < image.size(); at += chunk) {
    const size_t length = std::min(chunk, image.size() - at);
    scanner.feed(reinterpret_cast<const uint8_t*>(image.data() + at), length);
  }
  return scanner;
}

const std::string kMarker = version_tag::DATA_LAYOUT_MARKER;

TEST(VersionTagScanner, AnImageWithTheMarkerKnowsTheDataFolder) {
  // The marker sits anywhere in the image, before or after the version tag.
  for (const std::string image : {std::string("xx") + kMarker + "yyORBITINK-VERSION-V1:0.1.0-beta.3;zz",
                                  std::string("xxORBITINK-VERSION-V1:0.1.0-beta.4;") + "yy" + kMarker + "zz"}) {
    for (size_t chunk : {1u, 3u, 7u, 4096u}) {
      const auto scanner = scan(image, chunk);
      EXPECT_TRUE(scanner.knowsDataFolder()) << chunk;
      EXPECT_TRUE(scanner.found());
    }
  }
}

TEST(VersionTagScanner, AnOlderImageDoesNot) {
  // beta.2 and older: a version tag but no marker; CrossPoint BookOrbit: neither. A
  // truncated marker or one with a different number is not the marker.
  for (const std::string image : {std::string("xxORBITINK-VERSION-V1:0.1.0-beta.2;yy"), std::string("no tag at all"),
                                  std::string("ORBITINK-DATA-LAYOUT-") + "x", std::string("ORBITINK-DATA-LAYOUT-2")}) {
    for (size_t chunk : {1u, 5u, 4096u}) {
      EXPECT_FALSE(scan(image, chunk).knowsDataFolder()) << image;
    }
  }
}

TEST(VersionTagScanner, TheVersionIsStillRead) {
  const auto scanner = scan(std::string("ORBIT ORBITINK-VERSION-V1:0.1.0-beta.3;") + kMarker, 2);
  EXPECT_STREQ(scanner.version(), "0.1.0-beta.3");
  EXPECT_TRUE(scanner.sameAsRunning());
}

}  // namespace
