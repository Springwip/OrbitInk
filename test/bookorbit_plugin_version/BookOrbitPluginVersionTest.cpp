#include <gtest/gtest.h>

#include <cstring>
#include <regex>
#include <string>

#include "BookOrbitPluginVersion.h"

namespace {
std::string fmt(const char* version) {
  char out[BookOrbitPluginVersion::kMaxLength + 1];
  return BookOrbitPluginVersion::format(version, out, sizeof(out));
}

// BookOrbit's parseSemver (server/src/common/utils/semver.utils.ts) and its 1.4.0 floor.
bool serverAcceptsWithoutManualUpdate(const std::string& v) {
  std::smatch m;
  if (!std::regex_search(v, m, std::regex("^v?(\\d+)\\.(\\d+)\\.(\\d+)"))) return false;
  const int a = std::stoi(m[1]), b = std::stoi(m[2]), c = std::stoi(m[3]);
  return a != 1 ? a > 1 : (b != 4 ? b > 4 : c >= 0);
}
}  // namespace

TEST(BookOrbitPluginVersion, KeepsTheReleaseCoreAndDropsTheSuffix) {
  EXPECT_EQ(fmt("2.1.0-beta.4"), "2.1.0-orbitink");
  EXPECT_EQ(fmt("2.1.0"), "2.1.0-orbitink");
  EXPECT_EQ(fmt("v2.10.3-rc.12+dev.abcdef12"), "2.10.3-orbitink");
}

TEST(BookOrbitPluginVersion, NeverExceedsTheServerCap) {
  EXPECT_EQ(fmt("999.999.999-beta.1"), "999.999.999-orbitink");
  EXPECT_EQ(fmt("999.999.999-beta.1").size(), BookOrbitPluginVersion::kMaxLength);
  EXPECT_EQ(fmt("1000.0.0"), BookOrbitPluginVersion::kFallback);
}

TEST(BookOrbitPluginVersion, UnparsableVersionsFallBack) {
  EXPECT_EQ(fmt(nullptr), BookOrbitPluginVersion::kFallback);
  EXPECT_EQ(fmt(""), BookOrbitPluginVersion::kFallback);
  EXPECT_EQ(fmt("dev"), BookOrbitPluginVersion::kFallback);
  EXPECT_EQ(fmt("2.1"), BookOrbitPluginVersion::kFallback);
  EXPECT_EQ(fmt("2.1.x"), BookOrbitPluginVersion::kFallback);
}

TEST(BookOrbitPluginVersion, ServerNoLongerFlagsAManualUpdate) {
  EXPECT_FALSE(serverAcceptsWithoutManualUpdate("crossink-bo-1"));  // the old value
  EXPECT_TRUE(serverAcceptsWithoutManualUpdate(fmt("2.1.0-beta.4")));
  EXPECT_TRUE(serverAcceptsWithoutManualUpdate(BookOrbitPluginVersion::kFallback));
}

TEST(BookOrbitPluginVersion, SmallBufferStaysTerminated) {
  char tiny[4];
  BookOrbitPluginVersion::format("2.1.0", tiny, sizeof(tiny));
  EXPECT_EQ(std::strlen(tiny), 0u);
}
