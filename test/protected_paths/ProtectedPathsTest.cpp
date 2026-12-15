#include <gtest/gtest.h>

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
