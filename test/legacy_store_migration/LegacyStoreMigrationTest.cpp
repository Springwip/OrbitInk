// The old binary stores (state.bin, recent.bin, wifi.bin) moved to JSON by loadFromFile(), on a
// card that fails on purpose. A file cut short, a damaged length or a failed save must leave the
// store as it was and the old file in place for the next boot.
#include <ArduinoJson.h>
#include <CrossPointState.h>
#include <HalStorage.h>
#include <RecentBooksStore.h>
#include <WifiCredentialStore.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {
const std::string DIR = "/.orbitink";

struct Bytes {
  std::vector<uint8_t> data;
  Bytes& u8(const uint8_t v) {
    data.push_back(v);
    return *this;
  }
  template <typename T>
  Bytes& pod(const T v) {
    const auto* p = reinterpret_cast<const uint8_t*>(&v);
    data.insert(data.end(), p, p + sizeof(T));
    return *this;
  }
  Bytes& str(const std::string& s) {
    pod<uint32_t>(static_cast<uint32_t>(s.size()));
    data.insert(data.end(), s.begin(), s.end());
    return *this;
  }
  std::vector<uint8_t> cut(const size_t keep) const { return {data.begin(), data.begin() + static_cast<long>(keep)}; }
};

Bytes stateBin(const std::string& path) {
  Bytes b;
  b.u8(5).str(path).u8(UINT8_MAX).u8(7).u8(1).pod<uint16_t>(3).pod<float>(0.5f);
  return b;
}

Bytes recentBin() {
  Bytes b;
  b.u8(3).u8(2);
  b.str("/Books/a.epub").str("A title").str("An author").str("");
  b.str("/Books/b.txt").str("B title").str("").str("");
  return b;
}

std::string legacyObfuscated(std::string s) {
  static constexpr uint8_t KEY[] = {0x43, 0x72, 0x6F, 0x73, 0x73, 0x50, 0x6F, 0x69, 0x6E, 0x74};
  for (size_t i = 0; i < s.size(); ++i) s[i] ^= KEY[i % sizeof(KEY)];
  return s;
}

Bytes wifiBin() {
  Bytes b;
  b.u8(2).str("Home").u8(1).str("Home").str(legacyObfuscated("secret-pass"));
  return b;
}

bool has(const std::string& path) { return Storage.exists(path.c_str()); }

class LegacyStores : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.mkdir(DIR.c_str());
    // Spend the stores' lazy first load on an empty card, so the tests drive loadFromFile().
    (void)RECENT_BOOKS.getCount();
    APP_STATE.openEpubPath = "/kept.epub";
  }
};
}  // namespace

// --- state.bin ---

TEST_F(LegacyStores, StateIsMigratedThenArchived) {
  Storage.put(DIR + "/state.bin", stateBin("/Books/a.epub").data);
  EXPECT_TRUE(APP_STATE.loadFromFile());
  EXPECT_EQ(APP_STATE.openEpubPath, "/Books/a.epub");
  EXPECT_EQ(APP_STATE.readerActivityLoadCount, 7);
  EXPECT_TRUE(has(DIR + "/state.json"));
  EXPECT_TRUE(has(DIR + "/state.bin.bak"));
}

TEST_F(LegacyStores, TruncatedStateIsRefusedAndKept) {
  Storage.put(DIR + "/state.bin", stateBin("/Books/a.epub").cut(12));
  EXPECT_FALSE(APP_STATE.loadFromFile());
  EXPECT_EQ(APP_STATE.openEpubPath, "/kept.epub");
  EXPECT_TRUE(has(DIR + "/state.bin"));
  EXPECT_FALSE(has(DIR + "/state.json"));
}

TEST_F(LegacyStores, DamagedStatePathLengthAllocatesNothing) {
  Bytes b;
  b.u8(5).pod<uint32_t>(0xFFFFFFF0u);
  Storage.put(DIR + "/state.bin", b.data);
  EXPECT_FALSE(APP_STATE.loadFromFile());
  EXPECT_EQ(APP_STATE.openEpubPath, "/kept.epub");
  EXPECT_TRUE(has(DIR + "/state.bin"));
}

TEST_F(LegacyStores, StateStaysWhenTheSaveFails) {
  Storage.put(DIR + "/state.bin", stateBin("/Books/a.epub").data);
  Storage.faults().failOpenWrite.insert(DIR + "/state.json.tmp");
  EXPECT_FALSE(APP_STATE.loadFromFile());
  EXPECT_TRUE(has(DIR + "/state.bin"));
}

// --- recent.bin ---

TEST_F(LegacyStores, RecentBooksAreMigratedThenArchived) {
  Storage.put(DIR + "/recent.bin", recentBin().data);
  EXPECT_TRUE(RECENT_BOOKS.loadFromFile());
  ASSERT_EQ(RECENT_BOOKS.getCount(), 2);
  EXPECT_EQ(RECENT_BOOKS.getBooks()[0].title, "A title");
  EXPECT_TRUE(has(DIR + "/recent.json"));
  EXPECT_TRUE(has(DIR + "/recent.bin.bak"));
}

TEST_F(LegacyStores, RecentBooksStayWhenTheSaveFails) {
  Storage.put(DIR + "/recent.bin", recentBin().data);
  Storage.faults().failOpenWrite.insert(DIR + "/recent.json.tmp");
  RECENT_BOOKS.loadFromFile();
  EXPECT_TRUE(has(DIR + "/recent.bin")) << "recent.bin was archived although recent.json was not written";
  EXPECT_FALSE(has(DIR + "/recent.bin.bak"));
}

TEST_F(LegacyStores, TruncatedRecentBooksAreRefusedAndKept) {
  Storage.put(DIR + "/recent.bin", recentBin().cut(30));
  EXPECT_FALSE(RECENT_BOOKS.loadFromFile());
  EXPECT_TRUE(has(DIR + "/recent.bin"));
  EXPECT_FALSE(has(DIR + "/recent.json"));
}

TEST_F(LegacyStores, VersionTwoRecentBooksKeepTheirOrder) {
  // Version 2 wrote a path, a title and an author for every book.
  Bytes b;
  b.u8(2).u8(2).str("/Books/a.epub").str("A").str("Ann").str("/Books/b.epub").str("B").str("Bob");
  Storage.put(DIR + "/recent.bin", b.data);
  EXPECT_TRUE(RECENT_BOOKS.loadFromFile());
  ASSERT_EQ(RECENT_BOOKS.getCount(), 2);
  EXPECT_EQ(RECENT_BOOKS.getBooks()[1].path, "/Books/b.epub");
  EXPECT_EQ(RECENT_BOOKS.getBooks()[1].title, "B");
}

// --- wifi.bin ---
// The Wi-Fi store loads once per process, on first use: each case loads it in a child process
// and exits with 0 when every check held, or with the number of the first one that failed.

int wifiNetworkIsThere() {
  const auto cred = WIFI_STORE.findCredential("Home");
  if (!cred.has_value()) return 1;
  if (cred->password != "secret-pass") return 2;
  if (!has(DIR + "/wifi.json")) return 3;
  if (!has(DIR + "/wifi.bin.bak")) return 4;
  return 0;
}

int wifiFileKeptAndNothingSaved() {
  if (WIFI_STORE.getCredentialCount() != 0) return 1;
  if (!has(DIR + "/wifi.bin")) return 2;
  if (has(DIR + "/wifi.json")) return 3;
  return 0;
}

TEST_F(LegacyStores, WifiNetworksAreMigratedThenArchived) {
  EXPECT_EXIT(
      {
        Storage.put(DIR + "/wifi.bin", wifiBin().data);
        std::exit(wifiNetworkIsThere());
      },
      ::testing::ExitedWithCode(0), "");
}

TEST_F(LegacyStores, TruncatedWifiFileIsRefusedAndKept) {
  EXPECT_EXIT(
      {
        Storage.put(DIR + "/wifi.bin", wifiBin().cut(14));
        std::exit(wifiFileKeptAndNothingSaved());
      },
      ::testing::ExitedWithCode(0), "");
}

TEST_F(LegacyStores, DamagedWifiLengthAllocatesNothing) {
  EXPECT_EXIT(
      {
        Bytes b;
        b.u8(2).pod<uint32_t>(0x7FFFFFF0u);
        Storage.put(DIR + "/wifi.bin", b.data);
        std::exit(wifiFileKeptAndNothingSaved());
      },
      ::testing::ExitedWithCode(0), "");
}

// --- wifi.json ---

// Every network the store accepts is still there after a restart, and the one past the limit
// is refused aloud: the Wi-Fi page tells the reader so.
int everyAcceptedNetworkSurvivesARestart() {
  constexpr int kNetworks = 32;
  for (int i = 0; i < kNetworks; i++) {
    if (!WIFI_STORE.addCredential("Network " + std::to_string(i), "password-" + std::to_string(i))) return 1;
  }
  if (WIFI_STORE.addCredential("One too many", "password")) return 2;
  // A known network can still change its password when the list is full.
  if (!WIFI_STORE.addCredential("Network 0", "changed")) return 3;

  JsonDocument saved;
  std::string json;
  if (!Storage.readFileToString("TEST", DIR + "/wifi.json", 50000, json) || deserializeJson(saved, json)) return 4;
  if (!WIFI_STORE.fromJson(saved) || WIFI_STORE.getCredentialCount() != kNetworks) return 5;
  const auto last = WIFI_STORE.findCredential("Network 31");
  if (!last.has_value() || last->password != "password-31") return 6;
  return WIFI_STORE.findCredential("Network 0")->password == "changed" ? 0 : 7;
}

TEST_F(LegacyStores, EveryAcceptedWifiNetworkSurvivesARestart) {
  EXPECT_EXIT(std::exit(everyAcceptedNetworkSurvivesARestart()), ::testing::ExitedWithCode(0), "");
}

int aRefusedWifiSaveIsReported() {
  Storage.faults().failOpenWrite.insert(DIR + "/wifi.json.tmp");
  return WIFI_STORE.addCredential("Home", "password") ? 1 : 0;
}

TEST_F(LegacyStores, ARefusedWifiSaveIsReported) {
  EXPECT_EXIT(std::exit(aRefusedWifiSaveIsReported()), ::testing::ExitedWithCode(0), "");
}
