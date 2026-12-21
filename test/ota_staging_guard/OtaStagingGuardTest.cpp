#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <string>

namespace {

std::string sourceFile(const char* path) {
  std::ifstream source(path);
  return {std::istreambuf_iterator<char>(source), std::istreambuf_iterator<char>()};
}

TEST(OtaStagingGuard, ValidatesBoardTaggedImageBeforeFlashCanStart) {
  const std::string source = sourceFile(OTA_UPDATER_SOURCE_PATH);
  const std::string flasher = sourceFile(FIRMWARE_FLASHER_SOURCE_PATH);
  ASSERT_FALSE(source.empty());
  ASSERT_FALSE(flasher.empty());

  // The old streaming path could start esp_ota before a board tag in a later
  // .rodata chunk was found. Keep direct OTA writes out of OtaUpdater.
  EXPECT_EQ(source.find("esp_ota_begin("), std::string::npos);
  EXPECT_EQ(source.find("esp_ota_write("), std::string::npos);

  const size_t validation = source.find("firmware_flash::validateOpenImageFile(stagedFile");
  const size_t rejection = source.find("validationResult == firmware_flash::Result::BAD_CHIP ||");
  const size_t flash = source.find("firmware_flash::flashValidatedFile(");
  ASSERT_NE(validation, std::string::npos);
  ASSERT_NE(rejection, std::string::npos);
  ASSERT_NE(flash, std::string::npos);
  EXPECT_LT(validation, rejection);
  EXPECT_LT(rejection, flash);

  // The shared open-file path must not reopen by pathname after validation;
  // otherwise a staged file could be replaced before its first erase/write.
  const size_t flashValidated = flasher.find("Result flashValidatedFile(HalFile& file");
  const size_t pathFlasher = flasher.find("Result flashFromSdPath(");
  ASSERT_NE(flashValidated, std::string::npos);
  ASSERT_NE(pathFlasher, std::string::npos);
  EXPECT_EQ(flasher.substr(flashValidated, pathFlasher - flashValidated).find("Storage.openFileForRead"),
            std::string::npos);

  const std::string sharedPathFlasher = flasher.substr(pathFlasher);
  const size_t sharedValidation = sharedPathFlasher.find("validateOpenImageFile(file");
  const size_t sharedFlash = sharedPathFlasher.find("flashValidatedFile(file");
  ASSERT_NE(sharedValidation, std::string::npos);
  ASSERT_NE(sharedFlash, std::string::npos);
  EXPECT_LT(sharedValidation, sharedFlash);
}

// Newt audit n° 3: the written slot is read back and compared with the validated image
// before switchBootImage() can prepare data folders or change otadata; a refusal returns
// first, so the running image stays selected.
TEST(OtaStagingGuard, WrittenImageIsReadBackBeforeTheBootSwitch) {
  const std::string flasher = sourceFile(FIRMWARE_FLASHER_SOURCE_PATH);
  const std::string updater = sourceFile(OTA_UPDATER_SOURCE_PATH);
  ASSERT_FALSE(flasher.empty());
  const size_t begin = flasher.find("Result flashValidatedFile(HalFile& file, const ImageDigest& validated");
  const size_t end = flasher.find("Result flashFromSdPath(");
  ASSERT_NE(begin, std::string::npos);
  ASSERT_NE(end, std::string::npos);
  const std::string body = flasher.substr(begin, end - begin);
  const size_t lastWrite = body.rfind("esp_partition_write(");
  const size_t verify = body.find("verifyWrittenImage(written, dest->size, runningPartitionChipId(), validated)");
  const size_t refuse = body.find("if (verified != Result::OK) return verified;");
  const size_t switchBoot = body.find("switchBootImage(");
  ASSERT_NE(lastWrite, std::string::npos);
  ASSERT_NE(verify, std::string::npos);
  ASSERT_NE(refuse, std::string::npos);
  ASSERT_NE(switchBoot, std::string::npos);
  EXPECT_LT(lastWrite, verify);
  EXPECT_LT(verify, refuse);
  EXPECT_LT(refuse, switchBoot);
  EXPECT_EQ(body.find("switchBootImage(", switchBoot + 1), std::string::npos);

  // Both install paths hand the digest of their validation pass to the flasher.
  EXPECT_NE(flasher.find("validateOpenImageFile(file, dest->size, &validated)"), std::string::npos);
  EXPECT_NE(flasher.find("flashValidatedFile(file, validated, onProgress, ctx)"), std::string::npos);
  EXPECT_NE(updater.find("validateOpenImageFile(stagedFile, updatePartition->size, &validated)"), std::string::npos);
  EXPECT_NE(updater.find("stagedFile, validated,"), std::string::npos);
}

// beta.3 REV-w: every installed image goes through switchBootImage, whose steps are the
// data-folder functions in BootImageSwitch.h's order (test/boot_image_switch drives that
// order): a cancelled install of an older image must bring the data folder back.
TEST(OtaStagingGuard, BootImageSwitchUsesTheDataFolderSteps) {
  const std::string flasher = sourceFile(FIRMWARE_FLASHER_SOURCE_PATH);
  ASSERT_FALSE(flasher.empty());
  const size_t steps = flasher.find("static constexpr BootSwitchSteps kSteps = {");
  ASSERT_NE(steps, std::string::npos);
  const size_t prepare = flasher.find("data_folders::prepareForImage,", steps);
  const size_t switchTo = flasher.find("ota_boot::switchTo(", steps);
  const size_t restore = flasher.find("data_folders::restoreAfterCancelledInstall,", steps);
  const size_t end = flasher.find("};", steps);
  ASSERT_NE(prepare, std::string::npos);
  ASSERT_NE(switchTo, std::string::npos);
  ASSERT_NE(restore, std::string::npos);
  EXPECT_LT(prepare, switchTo);
  EXPECT_LT(switchTo, restore);
  EXPECT_LT(restore, end);
  EXPECT_NE(flasher.find("runBootSwitch(dest, knowsDataFolder, kSteps)"), std::string::npos);
  // No other way to the otadata switch in this file.
  EXPECT_EQ(flasher.find("ota_boot::switchTo(", switchTo + 1), std::string::npos);
  EXPECT_EQ(flasher.find("esp_ota_set_boot_partition("), std::string::npos);
}

}  // namespace
