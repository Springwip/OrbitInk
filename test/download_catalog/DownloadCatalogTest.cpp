#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DownloadCatalog.h"

namespace {
const std::string SHA(64, 'a');

std::string line(const std::string& name, const std::string& size = "42", const std::string& sha = SHA) {
  return R"({"name":")" + name + R"(","label":"Français","size":)" + size + R"(,"sha256":")" + sha + "\"}";
}

std::string list(const std::string& lines, const int version = 1) {
  return "{\"version\":" + std::to_string(version) + ",\"dictionaries\":[" + lines + "]}";
}

bool accepted(const std::string& json) {
  std::vector<DownloadCatalog::Edition> editions(1);
  const bool ok = DownloadCatalog::parse(json, "dictionaries", editions);
  EXPECT_EQ(ok, !editions.empty());
  return ok;
}
}  // namespace

TEST(DownloadCatalog, ReadsTheListInItsOrder) {
  std::vector<DownloadCatalog::Edition> editions;
  ASSERT_TRUE(
      DownloadCatalog::parse(list(line("wiktionnaire-fr", "50617852") + "," + line("a2")), "dictionaries", editions));
  ASSERT_EQ(editions.size(), 2u);
  EXPECT_EQ(editions[0].name, "wiktionnaire-fr");
  EXPECT_EQ(editions[0].label, "Français");
  EXPECT_EQ(editions[0].bytes, 50617852u);
  EXPECT_EQ(editions[0].sha256, SHA);
  EXPECT_EQ(editions[1].name, "a2");
}

TEST(DownloadCatalog, RefusesTheListOfSomethingElse) {
  std::vector<DownloadCatalog::Edition> editions;
  EXPECT_FALSE(DownloadCatalog::parse(list(line("a")), "languages", editions));
}

TEST(DownloadCatalog, RefusesNamesThatCouldLeaveTheFolder) {
  for (const char* name : {"", "../books", "a/b", ".hidden", "a.b", "A", "a b", "-a"}) {
    EXPECT_FALSE(accepted(list(line("ok") + "," + line(name)))) << name;
  }
  EXPECT_FALSE(accepted(list(line(std::string(49, 'a')))));
}

TEST(DownloadCatalog, RefusesALineWithoutItsSizeOrDigest) {
  EXPECT_FALSE(accepted(list(line("a", "0"))));
  EXPECT_FALSE(accepted(list(line("a", "-1"))));
  EXPECT_FALSE(accepted(list(line("a", "42", "abc"))));
  EXPECT_FALSE(accepted(list(line("a", "42", std::string(64, 'g')))));
}

TEST(DownloadCatalog, RefusesAnotherVersionOrADamagedList) {
  EXPECT_FALSE(accepted(list(line("a"), 2)));
  EXPECT_FALSE(accepted(list("")));
  EXPECT_FALSE(accepted(list(line("a")).substr(0, 60)));
  EXPECT_FALSE(accepted("<html></html>"));
  EXPECT_FALSE(accepted(list(line("a")) + std::string(DownloadCatalog::MAX_BYTES, ' ')));
}
