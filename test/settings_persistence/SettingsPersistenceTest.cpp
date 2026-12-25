// CrossPointSettings::loadFromFile() on a card that fails on purpose: the language.bin and
// settings.bin migrations from older firmware, and how they treat a save that did not happen,
// a file that could not be opened or read, and a truncated file.
#include <AppVersion.h>
#include <CrossPointSettings.h>
#include <HalStorage.h>
#include <ScalableBuiltins.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "SettingsList.h"
#include "util/PluginLocations.h"

// Collaborators of CrossPointSettings.cpp that the load and migration paths do not exercise.
const char* AppVersion::version() { return "2.1.0-beta.5"; }
bool PluginLocations::anyPluginInstalledOnDisk() { return false; }
int scalableBuiltinReaderFontId(unsigned, unsigned) { return 0; }
void forEachBaseSetting(SettingVisitor, void*) {}

namespace {
const std::string DIR = "/.orbitink";
const std::string JSON = DIR + "/crossink-settings.json";
const std::string JSON_TMP = JSON + ".tmp";
const std::string LEGACY_JSON = DIR + "/settings.json";
const std::string BIN = DIR + "/settings.bin";
const std::string BIN_BAK = DIR + "/settings.bin.bak";
const std::string LANG = DIR + "/language.bin";
const std::string LANG_BAK = DIR + "/language.bin.bak";

constexpr uint8_t FRENCH_V1 = 2;  // V1_LANGUAGES order
constexpr size_t BINARY_FIELDS = 27;

// A settings.bin of version 2 with every field the migration knows, all valid.
std::vector<uint8_t> settingsBin(const size_t presentFields = BINARY_FIELDS) {
  std::vector<uint8_t> fields(BINARY_FIELDS, 0);
  fields[1] = 0;   // extraParagraphSpacing
  fields[4] = 1;   // orientation: landscape
  fields[10] = 2;  // paragraphAlignment
  fields[12] = 3;  // refreshFrequency
  fields[18] = 1;  // hyphenationEnabled
  fields[20] = 0;  // uiTheme
  fields[26] = 0;  // embeddedStyle
  std::vector<uint8_t> bytes = {2, static_cast<uint8_t>(BINARY_FIELDS)};
  bytes.insert(bytes.end(), fields.begin(), fields.begin() + static_cast<long>(presentFields));
  return bytes;
}

size_t writesOf(const std::string& path) {
  size_t count = 0;
  for (const auto& opened : Storage.faults().writeOpens) count += opened == path;
  return count;
}

class SettingsLoad : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    Storage.mkdir(DIR.c_str());
    // The settings are a process-wide singleton: put back what these tests look at.
    std::strcpy(SETTINGS.languageCode, "EN");
    SETTINGS.orientation = CrossPointSettings::PORTRAIT;
    SETTINGS.refreshFrequency = CrossPointSettings::REFRESH_15;
    SETTINGS.hyphenationEnabled = 0;
    SETTINGS.paragraphAlignment = CrossPointSettings::JUSTIFIED;
    SETTINGS.extraParagraphSpacing = 1;
    SETTINGS.embeddedStyle = 1;
  }
  bool has(const std::string& path) { return Storage.exists(path.c_str()); }
};
}  // namespace

TEST_F(SettingsLoad, LanguageFileIsMigratedThenArchived) {
  Storage.put(LANG, {1, FRENCH_V1});
  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_STREQ(SETTINGS.languageCode, "FR");
  EXPECT_TRUE(has(JSON));
  EXPECT_FALSE(has(LANG));
  EXPECT_TRUE(has(LANG_BAK));
}

TEST_F(SettingsLoad, LanguageFileStaysWhenTheSaveFails) {
  Storage.put(LANG, {1, FRENCH_V1});
  Storage.faults().failOpenWrite.insert(JSON_TMP);
  EXPECT_FALSE(SETTINGS.loadFromFile()) << "a migration that saved nothing reported success";
  EXPECT_TRUE(has(LANG)) << "language.bin was archived although its language was not saved";
  EXPECT_FALSE(has(LANG_BAK));
}

TEST_F(SettingsLoad, UnopenableLanguageFileStaysForTheNextBoot) {
  Storage.put(LANG, {1, FRENCH_V1});
  Storage.faults().failOpenRead.insert(LANG);
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_STREQ(SETTINGS.languageCode, "EN");
  EXPECT_TRUE(has(LANG));
  EXPECT_FALSE(has(JSON)) << "defaults were saved over a language that could not be read";
}

TEST_F(SettingsLoad, LanguageReadErrorStaysForTheNextBoot) {
  Storage.put(LANG, {1, FRENCH_V1});
  Storage.faults().readErrorAt[LANG] = 1;
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_STREQ(SETTINGS.languageCode, "EN");
  EXPECT_TRUE(has(LANG));
}

TEST_F(SettingsLoad, TruncatedLanguageFileChangesNothing) {
  Storage.put(LANG, {1});
  SETTINGS.loadFromFile();
  EXPECT_STREQ(SETTINGS.languageCode, "EN");
  EXPECT_FALSE(has(JSON));
}

TEST_F(SettingsLoad, BinarySettingsAreMigratedWithOneSave) {
  Storage.put(BIN, settingsBin());
  Storage.put(LANG, {1, FRENCH_V1});
  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_EQ(SETTINGS.orientation, 1);
  EXPECT_EQ(SETTINGS.refreshFrequency, 3);
  EXPECT_EQ(SETTINGS.hyphenationEnabled, 1);
  EXPECT_EQ(SETTINGS.paragraphAlignment, 2);
  EXPECT_STREQ(SETTINGS.languageCode, "FR");
  EXPECT_EQ(writesOf(JSON_TMP), 1u) << "the combined migration saved the settings more than once";
  EXPECT_TRUE(has(BIN_BAK));
  EXPECT_TRUE(has(LANG_BAK));
  EXPECT_FALSE(has(BIN));
  EXPECT_FALSE(has(LANG));
}

// The retired front-button layout and assignments are skipped, and the fields after them stay aligned.
TEST_F(SettingsLoad, RetiredFrontButtonFieldsAreSkipped) {
  auto bytes = settingsBin();
  bytes[2 + 5] = 2;
  for (const auto [field, value] : {std::pair{21, 1}, {22, 2}, {23, 0}, {24, 3}}) bytes[2 + field] = value;
  Storage.put(BIN, bytes);
  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_EQ(SETTINGS.refreshFrequency, 3);
  EXPECT_EQ(SETTINGS.embeddedStyle, 0);
}

TEST_F(SettingsLoad, RetiredKOReaderSyncQuickActionStartsBookOrbitSync) {
  const std::string json = R"({"quickActionSlots":[8,3]})";
  Storage.put(JSON, std::vector<uint8_t>{json.begin(), json.end()});
  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_EQ(SETTINGS.quickActionSlots[0], CrossPointSettings::BOOKORBIT_SYNC);
  EXPECT_NE(SETTINGS.quickActionSlots[1], CrossPointSettings::BOOKORBIT_SYNC);
}

TEST_F(SettingsLoad, BinaryFilesStayWhenTheSaveFails) {
  Storage.put(BIN, settingsBin());
  Storage.put(LANG, {1, FRENCH_V1});
  Storage.faults().failOpenWrite.insert(JSON_TMP);
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_TRUE(has(BIN));
  EXPECT_TRUE(has(LANG)) << "language.bin was archived before the settings were saved";
}

TEST_F(SettingsLoad, TruncatedSettingsFileIsRefusedWithoutChangingAnything) {
  Storage.put(BIN, settingsBin(5));  // says 27 fields, holds 5
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_EQ(SETTINGS.orientation, CrossPointSettings::PORTRAIT);
  EXPECT_EQ(SETTINGS.refreshFrequency, CrossPointSettings::REFRESH_15);
  EXPECT_TRUE(has(BIN)) << "a truncated settings.bin was archived";
  EXPECT_FALSE(has(JSON));
}

TEST_F(SettingsLoad, SettingsReadErrorIsRefusedWithoutChangingAnything) {
  Storage.put(BIN, settingsBin());
  Storage.faults().readErrorAt[BIN] = 10;
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_EQ(SETTINGS.orientation, CrossPointSettings::PORTRAIT);
  EXPECT_EQ(SETTINGS.paragraphAlignment, CrossPointSettings::JUSTIFIED);
  EXPECT_TRUE(has(BIN));
  EXPECT_FALSE(has(JSON));
}

TEST_F(SettingsLoad, UnknownSettingsVersionIsLeftAlone) {
  auto bytes = settingsBin();
  bytes[0] = 9;
  Storage.put(BIN, bytes);
  EXPECT_FALSE(SETTINGS.loadFromFile());
  EXPECT_TRUE(has(BIN));
  EXPECT_FALSE(has(JSON));
}

TEST_F(SettingsLoad, LegacyJsonAndLanguageFileSaveOnce) {
  Storage.put(LEGACY_JSON, std::vector<uint8_t>{'{', '}'});
  Storage.put(LANG, {1, FRENCH_V1});
  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_STREQ(SETTINGS.languageCode, "FR");
  EXPECT_EQ(writesOf(JSON_TMP), 1u) << "the combined migration saved the settings more than once";
  EXPECT_TRUE(has(LANG_BAK));
}

TEST_F(SettingsLoad, UnreadableSettingsSurviveTheNextSave) {
  std::strcpy(SETTINGS.languageCode, "FR");
  ASSERT_TRUE(SETTINGS.saveToFile());
  std::strcpy(SETTINGS.languageCode, "EN");  // the default of a new boot

  Storage.faults().failOpenRead.insert(JSON);
  EXPECT_FALSE(SETTINGS.loadFromFile());
  Storage.faults().failOpenRead.clear();
  EXPECT_FALSE(SETTINGS.saveToFile()) << "defaults replaced settings that were never read";

  EXPECT_TRUE(SETTINGS.loadFromFile());
  EXPECT_STREQ(SETTINGS.languageCode, "FR");
  EXPECT_TRUE(SETTINGS.saveToFile());
}
