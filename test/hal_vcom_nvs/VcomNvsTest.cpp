// lib/hal/VcomNvs.h against a fake NVS: the reset keeps the SDK's three-commit order, so a
// power cut at any point leaves the old history or the empty one (CAL-r, beta.3 n° 37).
#include <VcomNvs.h>
#include <gtest/gtest.h>

#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {
using Store = std::map<std::string, std::vector<uint8_t>>;
Store committed;
Store staged;
int commitsLeft = -1;  // -1: no cut
esp_err_t getError = ESP_OK;

bool powered() { return commitsLeft != 0; }

void reset(const Store& start) {
  committed = start;
  staged = start;
  commitsLeft = -1;
  getError = ESP_OK;
}

std::vector<uint8_t> bytes(const void* value, size_t size) {
  const auto* p = static_cast<const uint8_t*>(value);
  return {p, p + size};
}

std::vector<uint8_t> historyBytes(const vcom_nvs::History& h) { return bytes(&h, sizeof(h)); }

vcom_nvs::History afterRestart() {
  staged = committed;  // a restart drops what was not committed
  vcom_nvs::History h{};
  EXPECT_TRUE(vcom_nvs::load(0, h));
  return h;
}
}  // namespace

esp_err_t nvs_get_u32(nvs_handle_t, const char* key, uint32_t* out) {
  if (getError != ESP_OK) return getError;
  const auto it = staged.find(key);
  if (it == staged.end()) return ESP_ERR_NVS_NOT_FOUND;
  if (it->second.size() != sizeof(*out)) return ESP_FAIL;
  memcpy(out, it->second.data(), sizeof(*out));
  return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* out, size_t* size) {
  const auto it = staged.find(key);
  if (it == staged.end()) return ESP_ERR_NVS_NOT_FOUND;
  if (it->second.size() > *size) return ESP_ERR_NVS_INVALID_LENGTH;
  memcpy(out, it->second.data(), it->second.size());
  *size = it->second.size();
  return ESP_OK;
}

esp_err_t nvs_set_u32(nvs_handle_t, const char* key, uint32_t value) {
  if (!powered()) return ESP_FAIL;
  staged[key] = bytes(&value, sizeof(value));
  return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* value, size_t size) {
  if (!powered()) return ESP_FAIL;
  staged[key] = bytes(value, size);
  return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t, const char* key) {
  if (!powered()) return ESP_FAIL;
  return staged.erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}

esp_err_t nvs_commit(nvs_handle_t) {
  if (!powered()) return ESP_FAIL;
  committed = staged;
  if (commitsLeft > 0) --commitsLeft;
  return ESP_OK;
}

namespace {
constexpr vcom_nvs::History kManual{3, {0x3c, 0x3e, 0x3d}};

TEST(VcomNvs, ClearLeavesAnEmptyHistoryAndNoBackup) {
  reset({{vcom_nvs::HISTORY_KEY, historyBytes(kManual)}});
  ASSERT_TRUE(vcom_nvs::clear(0));
  EXPECT_EQ(committed.count(vcom_nvs::PREVIOUS_KEY), 0u);
  const vcom_nvs::History h = afterRestart();
  EXPECT_EQ(h.count, 0);
}

// Pins the SDK's saveHistory() order (backup, blob, erase): the old history stays in force
// until the empty blob is committed AND the backup is gone.
TEST(VcomNvs, ACutAtAnyPointFollowsTheSdkOrder) {
  for (int cut = 0; cut <= 3; ++cut) {
    SCOPED_TRACE(cut);
    reset({{vcom_nvs::HISTORY_KEY, historyBytes(kManual)}});
    commitsLeft = cut;
    const bool done = vcom_nvs::clear(0);
    EXPECT_EQ(done, cut == 3);
    commitsLeft = -1;
    const vcom_nvs::History h = afterRestart();
    if (cut < 2) {
      // Before the empty blob is committed: the old readings, from the blob or the backup.
      EXPECT_EQ(h.count, 3);
      EXPECT_EQ(vcom_nvs::median3(h.readings[0], h.readings[1], h.readings[2]), 0x3d);
    } else if (cut == 2) {
      // Empty blob committed but the backup still there: the SDK keeps the backup, which
      // is the old history; the next clear (or SDK write) finishes the job.
      EXPECT_EQ(h.count, 3);
      ASSERT_TRUE(vcom_nvs::clear(0));
      EXPECT_EQ(afterRestart().count, 0);
    } else {
      EXPECT_EQ(h.count, 0);
    }
  }
}

TEST(VcomNvs, ABackupLeftByACutSdkWriteIsTheHistory) {
  uint32_t backup = 0;
  memcpy(&backup, &kManual, sizeof(backup));
  const vcom_nvs::History half{1, {0x40, 0, 0}};
  reset({{vcom_nvs::HISTORY_KEY, historyBytes(half)}, {vcom_nvs::PREVIOUS_KEY, bytes(&backup, sizeof(backup))}});
  vcom_nvs::History h{};
  ASSERT_TRUE(vcom_nvs::load(0, h));
  EXPECT_EQ(h.count, 3);
  EXPECT_EQ(h.readings[0], 0x3c);
  ASSERT_TRUE(vcom_nvs::clear(0));
  EXPECT_EQ(afterRestart().count, 0);
}

TEST(VcomNvs, AnUnreadableNvsIsNeverOverwritten) {
  reset({{vcom_nvs::HISTORY_KEY, historyBytes(kManual)}});
  getError = ESP_FAIL;
  EXPECT_FALSE(vcom_nvs::clear(0));
  getError = ESP_OK;
  EXPECT_EQ(afterRestart().count, 3);
}

TEST(VcomNvs, AForeignLayoutReadsAsEmpty) {
  const uint8_t wrongSize[6] = {3, 1, 2, 3, 4, 5};
  const vcom_nvs::History tooMany{7, {1, 2, 3}};
  reset({{vcom_nvs::HISTORY_KEY, bytes(wrongSize, sizeof(wrongSize))}});
  EXPECT_EQ(afterRestart().count, 0);
  reset({{vcom_nvs::HISTORY_KEY, historyBytes(tooMany)}});
  EXPECT_EQ(afterRestart().count, 0);
  reset({});
  EXPECT_EQ(afterRestart().count, 0);
}
std::string readFile(const char* path) {
  std::ifstream in(path);
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

// VCOM-g: VcomNvs.h copies a private part of the SDK. Fail on any SDK update that renames
// the namespace or a key, changes the blob or reorders saveHistory(), instead of letting
// "Back to Factory VCOM" report success while the SDK reads other keys.
TEST(VcomNvs, MatchesThePinnedSdk) {
  const std::string sdk = readFile(ORBITINK_SDK_UCVCOM);
  ASSERT_FALSE(sdk.empty()) << "freeink-sdk submodule missing: " << ORBITINK_SDK_UCVCOM;
  for (const std::string expected : {std::string("NVS_NAMESPACE[] = \"") + vcom_nvs::SDK_NAMESPACE + "\";",
                                     std::string("HISTORY_KEY[] = \"") + vcom_nvs::HISTORY_KEY + "\";",
                                     std::string("PREVIOUS_KEY[] = \"") + vcom_nvs::PREVIOUS_KEY + "\";",
                                     std::string("uint8_t count = 0;\n  uint8_t readings[3] = {};"),
                                     std::string("static_assert(sizeof(VcomHistory) == sizeof(uint32_t));")}) {
    EXPECT_NE(sdk.find(expected), std::string::npos) << "not in the SDK's UcVcom.cpp: " << expected;
  }
  const size_t save = sdk.find("static bool saveHistory(");
  ASSERT_NE(save, std::string::npos);
  const size_t backup = sdk.find("nvs_set_u32(nvs, PREVIOUS_KEY", save);
  const size_t blob = sdk.find("nvs_set_blob(nvs, HISTORY_KEY", save);
  const size_t erase = sdk.find("nvs_erase_key(nvs, PREVIOUS_KEY", save);
  ASSERT_NE(backup, std::string::npos);
  ASSERT_NE(blob, std::string::npos);
  ASSERT_NE(erase, std::string::npos);
  EXPECT_LT(backup, blob);
  EXPECT_LT(blob, erase);
  // The stock value the panel falls back on, named in the changelog and the A4 protocol.
  EXPECT_NE(readFile(ORBITINK_SDK_A4_DRIVER_H).find("STOCK_VCOM_DC = 0x32;"), std::string::npos);
}
}  // namespace
