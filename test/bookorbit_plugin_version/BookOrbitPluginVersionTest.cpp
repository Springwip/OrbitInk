#include <gtest/gtest.h>

#include <cstring>
#include <regex>
#include <string>

#include "BookOrbitPluginVersion.h"

namespace {
std::string fmt(const char* plugin, const char* firmware) {
  char out[BookOrbitPluginVersion::kMaxLength + 1];
  return BookOrbitPluginVersion::format(plugin, firmware, out, sizeof(out));
}

// BookOrbit's parseSemver (server/src/common/utils/semver.utils.ts): the leading three numbers.
int serverCompare(const std::string& a, const std::string& b) {
  const std::regex core("^v?(\\d+)\\.(\\d+)\\.(\\d+)");
  std::smatch ma, mb;
  if (!std::regex_search(a, ma, core) || !std::regex_search(b, mb, core)) return -2;
  for (int i = 1; i <= 3; ++i) {
    const int x = std::stoi(ma[i]), y = std::stoi(mb[i]);
    if (x != y) return x > y ? 1 : -1;
  }
  return 0;
}
}  // namespace

TEST(BookOrbitPluginVersion, StartsWithTheServersPluginVersion) {
  EXPECT_EQ(fmt("2.7.0", "1.0.0-rc.1"), "2.7.0-oi.1.0.0");
  EXPECT_EQ(fmt("2.7.0", "2.1.0-beta.10-dev-develop-2ab099b-eego_a4"), "2.7.0-oi.2.1.0");
  EXPECT_EQ(fmt("v2.8.1", "v2.0.0"), "2.8.1-oi.2.0.0");
}

TEST(BookOrbitPluginVersion, ServerShowsTheReaderUpToDate) {
  for (const char* plugin : {"2.7.0", "1.4.0", "10.20.30"}) {
    const std::string sent = fmt(plugin, "1.0.0");
    EXPECT_EQ(serverCompare(plugin, sent), 0) << sent;  // not newer: no update offered
  }
  EXPECT_GE(serverCompare(fmt("2.7.0", "1.0.0"), "1.4.0"), 0);  // no manual update
}

TEST(BookOrbitPluginVersion, FallsBackUntilTheServerHasAnswered) {
  EXPECT_EQ(fmt(nullptr, "1.0.0"), "2.7.0-oi.1.0.0");
  EXPECT_EQ(fmt("", "1.0.0"), "2.7.0-oi.1.0.0");
  EXPECT_EQ(fmt("unknown", "1.0.0"), "2.7.0-oi.1.0.0");
  EXPECT_EQ(fmt("1000.0.0", "1.0.0"), "2.7.0-oi.1.0.0");
}

TEST(BookOrbitPluginVersion, NeverExceedsTheServerCap) {
  EXPECT_EQ(fmt("999.999.999", "999.999.999"), "999.999.999-orbitink");
  EXPECT_EQ(fmt("999.999.999", "1.0.0"), "999.999.999-oi.1.0.0");
  EXPECT_EQ(fmt("999.999.999", "1.0.0").size(), BookOrbitPluginVersion::kMaxLength);
  EXPECT_EQ(fmt("999.999.999", "1.0.10"), "999.999.999-orbitink");
  EXPECT_EQ(fmt("2.7.0", "dev"), "2.7.0-orbitink");
  EXPECT_EQ(fmt("2.7.0", nullptr), "2.7.0-orbitink");
  EXPECT_LE(fmt("99.99.99", "999.999.999").size(), BookOrbitPluginVersion::kMaxLength);
}

TEST(BookOrbitPluginVersion, ReadsOnlyALeadingCore) {
  char core[BookOrbitPluginVersion::kCoreCapacity];
  EXPECT_TRUE(BookOrbitPluginVersion::readCore("2.7.0-beta", core, sizeof(core)));
  EXPECT_STREQ(core, "2.7.0");
  EXPECT_FALSE(BookOrbitPluginVersion::readCore("2.7", core, sizeof(core)));
  EXPECT_STREQ(core, "");
  EXPECT_FALSE(BookOrbitPluginVersion::readCore("Local build", core, sizeof(core)));
}

TEST(BookOrbitPluginVersion, SmallBufferStaysTerminated) {
  char tiny[4];
  BookOrbitPluginVersion::format("2.7.0", "1.0.0", tiny, sizeof(tiny));
  EXPECT_EQ(std::strlen(tiny), 0u);
}
