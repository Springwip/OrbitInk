// What the over-the-air check makes of GitHub's answer: which statuses are a release to
// parse, and which release of a list a channel is offered.

#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "FirmwareVersion.h"
#include "OtaReleaseChoice.h"
#include "ReleaseJsonParser.h"

namespace {

using ota_release::Answer;
using ota_release::classify;

bool isOrbitInkAsset(const char* name) { return std::strncmp(name, "orbitink-eego_a4", 16) == 0; }

struct Pick {
  ReleaseJsonParser::Release newest{};
  int minimumRank = firmware_version::RANK_BETA;
};

void keep(void* ctx, const ReleaseJsonParser::Release& release) {
  auto* pick = static_cast<Pick*>(ctx);
  ota_release::keepNewest(pick->newest, release, pick->minimumRank);
}

std::string release(const std::string& tag) {
  return R"({"tag_name":")" + tag + R"(","assets":[{"name":"orbitink-eego_a4.bin","size":5000000,)" +
         R"("browser_download_url":"https://example.invalid/)" + tag + R"(.bin"}]})";
}

std::string pickFrom(const std::string& json, const int minimumRank) {
  Pick pick;
  pick.minimumRank = minimumRank;
  ReleaseJsonParser parser(isOrbitInkAsset, keep, &pick);
  parser.feed(json.data(), json.size());
  return pick.newest.tagFound ? pick.newest.tagName : "";
}

std::string fileText(const char* path) {
  std::ifstream in(path);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

TEST(OtaReleaseChoice, OnlyASuccessIsAReleaseToParse) {
  for (const bool listed : {false, true}) {
    EXPECT_EQ(classify(200, listed), Answer::Release);
    for (const int status : {403, 429, 500, 502, 503, 301, 0, -1}) {
      SCOPED_TRACE(status);
      EXPECT_EQ(classify(status, listed), Answer::Failed);
    }
  }
  // A 404 on /releases/latest is a repository without a final release yet; on the list it
  // is a failure like any other.
  EXPECT_EQ(classify(404, false), Answer::NoFinalRelease);
  EXPECT_EQ(classify(404, true), Answer::Failed);
}

// Six mixed releases, newest first, the beta behind five alphas: the Beta channel still
// finds it, and the Alpha rank takes the highest of all.
TEST(OtaReleaseChoice, ABetaBehindFiveAlphasIsStillOffered) {
  const std::string list = "[" + release("v2.2.0-alpha.5") + "," + release("v2.2.0-alpha.4") + "," +
                           release("v2.2.0-alpha.3") + "," + release("v2.2.0-alpha.2") + "," +
                           release("v2.2.0-alpha.1") + "," + release("v2.1.0-beta.4") + "]";
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_BETA), "v2.1.0-beta.4");
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_ALPHA), "v2.2.0-alpha.5");
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_FINAL), "");
}

TEST(OtaReleaseChoice, TheHighestVersionWinsWhateverTheListOrder) {
  const std::string list = "[" + release("rc-develop-abc1234") + "," + release("v2.1.0-beta.3") + "," +
                           release("v2.1.0") + "," + release("v2.1.0-rc.1") + "]";
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_BETA), "v2.1.0");
}

// The 1.0.0 candidates follow the 2.1.0 betas on the Beta channel, whatever the digits.
TEST(OtaReleaseChoice, TheFirstCandidateOfTheNewNumberingFollowsTheLastBeta) {
  const std::string list =
      "[" + release("v2.1.0-beta.10") + "," + release("v1.0.0-rc.1") + "," + release("v2.1.0-beta.9") + "]";
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_BETA), "v1.0.0-rc.1");
  EXPECT_EQ(pickFrom(list, firmware_version::RANK_FINAL), "");
  const std::string withFinal =
      "[" + release("v1.0.0") + "," + release("v1.0.0-rc.2") + "," + release("v2.1.0-beta.10") + "]";
  EXPECT_EQ(pickFrom(withFinal, firmware_version::RANK_BETA), "v1.0.0");
  EXPECT_EQ(pickFrom(withFinal, firmware_version::RANK_FINAL), "v1.0.0");
}

// The list holds ten releases, and every build reads OrbitInk's own releases, even one
// built without the platformio.ini URLs.
TEST(OtaReleaseChoice, TheReleaseFeedIsOrbitInksOwn) {
  const std::string ini = fileText(PLATFORMIO_INI_PATH);
  const std::string source = fileText(OTA_UPDATER_SOURCE_PATH);
  ASSERT_FALSE(ini.empty());
  ASSERT_FALSE(source.empty());
  EXPECT_NE(ini.find("repos/Springwip/OrbitInk/releases?per_page=10"), std::string::npos);
  EXPECT_NE(source.find("\"https://api.github.com/repos/Springwip/OrbitInk/releases/latest\""), std::string::npos);
  EXPECT_NE(source.find("\"https://api.github.com/repos/Springwip/OrbitInk/releases?per_page=10\""), std::string::npos);
  EXPECT_EQ(source.find("CrossInk/releases"), std::string::npos);
}
