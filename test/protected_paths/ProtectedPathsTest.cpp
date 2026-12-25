#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

#include "network/ProtectedPaths.h"

using protectedpaths::isPluginPath;
using protectedpaths::isSensitivePath;

TEST(ProtectedPaths, CredentialStoresAreSensitive) {
  EXPECT_TRUE(isSensitivePath("/.orbitink/wifi.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/opds.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/koreader.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/wifi.json.tmp"));
  EXPECT_TRUE(isSensitivePath("/.OrbitInk/WIFI.json"));
}

TEST(ProtectedPaths, BookOrbitAccountIsSensitive) {
  for (const char* name : {"/.orbitink/bookorbit.json", "/.orbitink/bookorbit.json.bak",
                           "/.orbitink/bookorbit.json.damaged", "/.OrbitInk/BookOrbit.json"}) {
    EXPECT_TRUE(isSensitivePath(name)) << name;
    EXPECT_FALSE(isPluginPath(name)) << name;
  }
  EXPECT_FALSE(isSensitivePath("/.orbitink/bookorbit_home.bin"));
}

// Every store that hides a secret names its file in its header: a new one must be listed too.
TEST(ProtectedPaths, EveryStoreWithObfuscatedSecretsIsListed) {
  namespace fs = std::filesystem;
  const auto read = [](const fs::path& path) {
    std::ostringstream text;
    text << std::ifstream(path).rdbuf();
    return text.str();
  };
  const std::regex filePath(R"re(getFilePath\(\) \{ return ORBITINK_DATA_DIR "([^"]+)"; \})re");
  int stores = 0;
  for (const char* folder : {"src", "lib"}) {
    for (const auto& entry : fs::recursive_directory_iterator(fs::path(REPO_ROOT_DIR) / folder)) {
      if (entry.path().extension() != ".cpp" || read(entry.path()).find("obfuscateToBase64(") == std::string::npos) {
        continue;
      }
      const std::string header = read(fs::path(entry.path()).replace_extension(".h"));
      std::smatch match;
      if (!std::regex_search(header, match, filePath)) continue;
      ++stores;
      EXPECT_TRUE(isSensitivePath((std::string(ORBITINK_DATA_DIR) + match[1].str()).c_str())) << match[1];
    }
  }
  EXPECT_GE(stores, 4);
}

TEST(ProtectedPaths, SpellingVariantsCannotDodgeTheMatch) {
  EXPECT_TRUE(isSensitivePath("/.orbitink/./wifi.json"));
  EXPECT_TRUE(isSensitivePath("//.orbitink//wifi.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/plugins/../wifi.json"));
  EXPECT_TRUE(isSensitivePath(".orbitink/opds.json"));
}

TEST(ProtectedPaths, NamesSdFatWouldTrimOrAliasStillMatch) {
  EXPECT_TRUE(isSensitivePath("/.orbitink/wifi.json."));
  EXPECT_TRUE(isSensitivePath("/.orbitink./wifi.json"));
  EXPECT_TRUE(isSensitivePath("/ .orbitink/ wifi.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink ./opds.json"));
  EXPECT_TRUE(isSensitivePath("/ORBITI~1/wifi.json"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/WIFI~1.JSO"));
  EXPECT_FALSE(isSensitivePath("/Books/Photos/IMG~1.JPG"));  // too deep to reach a store
  EXPECT_FALSE(isSensitivePath("/Books/a~b.epub"));
}

TEST(ProtectedPaths, EverythingElseStaysReachable) {
  EXPECT_FALSE(isSensitivePath("/.orbitink/recent.json"));
  EXPECT_FALSE(isSensitivePath("/.orbitink/library.idx"));
  EXPECT_FALSE(isSensitivePath("/.orbitink/month-wallpaper.json"));
  EXPECT_FALSE(isSensitivePath("/.fonts/Noto/Noto_14.cpfont"));
  EXPECT_FALSE(isSensitivePath("/Books/wifi.json"));
}

TEST(ProtectedPaths, PluginPathRules) {
  EXPECT_FALSE(isPluginPath("/.orbitink/plugins/../wifi.json"));
  EXPECT_FALSE(isPluginPath("/.orbitink/./koreader.json"));
  EXPECT_FALSE(isPluginPath("relative/path"));
  EXPECT_FALSE(isPluginPath("/"));
  EXPECT_TRUE(isPluginPath("/.orbitink/month-wallpaper.json"));
  EXPECT_TRUE(isPluginPath("/Books/new.epub"));
}

TEST(ProtectedPaths, LegacyStoresAndDirectoryMutationsStayProtected) {
  EXPECT_TRUE(isSensitivePath("/.orbitink/wifi.bin.bak"));
  EXPECT_TRUE(isSensitivePath("/.orbitink/plugin-install.txt.part"));
  EXPECT_FALSE(isSensitivePath("/.orbitink"));  // still browse other hidden files
  EXPECT_TRUE(isSensitivePath("/.orbitink", true));
  EXPECT_TRUE(isSensitivePath("/.orbitink/.", true));
  EXPECT_FALSE(isSensitivePath("/.orbitink/plugins", true));
  EXPECT_FALSE(isPluginPath(std::string("/books/new.epub\0/other", 22)));
  EXPECT_FALSE(isPluginPath("/books\\..\\.orbitink\\wifi.json"));
}

TEST(ProtectedPaths, LegacySettingsAndHashedFatAliasesStayProtected) {
  for (const char* name : {"/.orbitink/settings.json", "/.orbitink/settings.json.bak", "/.orbitink/settings.bin.tmp",
                           "/.OrbitInk/crossink-settings.json.davold", "/ORB~A123/wifi.json", "/cro~fabc/opds.json",
                           "/.orbitink/SET~ABCD.JSO"}) {
    EXPECT_TRUE(isSensitivePath(name)) << name;
    EXPECT_FALSE(isPluginPath(name)) << name;
  }
  EXPECT_FALSE(isSensitivePath("/Books/a~b.epub"));
  EXPECT_FALSE(isSensitivePath("/Books/Photos/ORB~A123.JPG"));
}
