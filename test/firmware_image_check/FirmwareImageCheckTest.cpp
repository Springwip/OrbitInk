// Newt audit n° 3: an install reads the written slot back before the boot selection
// changes. These tests feed verifyWrittenImage() the faults the audit lists: a failed read,
// one different byte, a short read, and a valid image that is not the one validated.
#include <gtest/gtest.h>
#include <openssl/sha.h>

#include <cstring>
#include <string>
#include <vector>

#include "FirmwareImageCheck.h"

namespace {

using firmware_flash::ImageDigest;
using firmware_flash::Result;

constexpr uint16_t kChipId = 0x0009;  // ESP32-S3
constexpr size_t kSlot = 0x640000;

// A minimal ESP image as the bootloader reads it: header, segments, XOR checksum at the end
// of the 16-byte padding, then (when hashAppended) the SHA-256 of everything before it.
std::vector<uint8_t> makeImage(const uint8_t fill, const bool hashAppended = true, const char* boardTag = nullptr) {
  std::vector<uint8_t> image(firmware_flash::HEADER_SIZE, 0);
  image[0] = firmware_flash::ESP_IMAGE_MAGIC;
  image[1] = 2;  // segments
  std::memcpy(image.data() + 12, &kChipId, sizeof(kChipId));
  image[23] = hashAppended ? 1 : 0;
  uint8_t checksum = firmware_flash::CHECKSUM_SEED;
  const uint32_t lengths[2] = {40 * 1024, 30 * 1024 + 12};
  for (int s = 0; s < 2; s++) {
    uint8_t segHeader[firmware_flash::SEG_HEADER_SIZE] = {};
    std::memcpy(segHeader + 4, &lengths[s], sizeof(uint32_t));
    image.insert(image.end(), segHeader, segHeader + sizeof(segHeader));
    std::vector<uint8_t> data(lengths[s]);
    for (size_t i = 0; i < data.size(); i++) data[i] = static_cast<uint8_t>(fill + i * 7 + s);
    if (boardTag && s == 1) std::memcpy(data.data() + 100, boardTag, std::strlen(boardTag));
    for (const uint8_t b : data) checksum ^= b;
    image.insert(image.end(), data.begin(), data.end());
  }
  const size_t padEnd = (image.size() + 16) & ~static_cast<size_t>(15);
  image.resize(padEnd, 0);
  image.back() = checksum;
  if (hashAppended) {
    uint8_t digest[SHA256_DIGEST_LENGTH];
    SHA256(image.data(), image.size(), digest);
    image.insert(image.end(), digest, digest + sizeof(digest));
  }
  return image;
}

// A byte source like an SD file or an app slot, with the faults to inject.
struct FaultySource {
  std::vector<uint8_t> bytes;
  size_t failAt = SIZE_MAX;   // the read crossing this offset fails
  size_t shortAt = SIZE_MAX;  // the read crossing this offset returns fewer bytes
  size_t position = 0;

  int read(uint8_t* out, size_t want) {
    if (position + want > bytes.size()) want = bytes.size() > position ? bytes.size() - position : 0;
    if (position <= failAt && failAt < position + want) return -1;
    if (position <= shortAt && shortAt < position + want) want = shortAt - position;
    std::memcpy(out, bytes.data() + position, want);
    position += want;
    return static_cast<int>(want);
  }
  bool seek(size_t to) {
    if (to > bytes.size()) return false;
    position = to;
    return true;
  }
  size_t fileSize() const { return bytes.size(); }
};

ImageDigest validatedDigest(const std::vector<uint8_t>& image) {
  FaultySource source{image};
  ImageDigest digest;
  EXPECT_EQ(firmware_flash::validateImage(source, kSlot, kChipId, &digest), Result::OK);
  return digest;
}

Result verify(std::vector<uint8_t> written, const ImageDigest& validated, size_t failAt = SIZE_MAX,
              size_t shortAt = SIZE_MAX) {
  FaultySource slot{std::move(written), failAt, shortAt};
  return firmware_flash::verifyWrittenImage(slot, kSlot, kChipId, validated);
}

// Newt audit n° 2: on a factory table the slot an update would write is 5 MiB. The
// published 2.1.0-beta.5 image (5,706,096 bytes) is refused on its size, before any read,
// so before the flasher could erase anything.
TEST(FirmwareImageCheck, RefusesTheBeta5ImageOnAFactorySlotBeforeReadingIt) {
  FaultySource beta5{std::vector<uint8_t>(5'706'096, 0xFF), /*failAt=*/0};
  beta5.bytes[0] = firmware_flash::ESP_IMAGE_MAGIC;
  EXPECT_EQ(firmware_flash::validateImage(beta5, 5 * 1024 * 1024, kChipId), Result::TOO_LARGE);
  EXPECT_EQ(beta5.position, 0u);
  EXPECT_NE(firmware_flash::validateImage(beta5, kSlot, kChipId), Result::TOO_LARGE);
}

TEST(FirmwareImageCheck, ValidationNamesTheWholeImage) {
  const auto image = makeImage(1);
  const ImageDigest digest = validatedDigest(image);
  EXPECT_EQ(digest.length, image.size());
  uint8_t expected[SHA256_DIGEST_LENGTH];
  SHA256(image.data(), image.size() - firmware_flash::SHA_TRAILER, expected);
  EXPECT_EQ(std::memcmp(digest.sha256, expected, sizeof(expected)), 0);
}

TEST(FirmwareImageCheck, AcceptsTheImageAsValidated) {
  const auto image = makeImage(1);
  EXPECT_EQ(verify(image, validatedDigest(image)), Result::OK);
}

TEST(FirmwareImageCheck, RefusesAFailedReadBack) {
  const auto image = makeImage(1);
  const ImageDigest validated = validatedDigest(image);
  EXPECT_EQ(verify(image, validated, 0), Result::VERIFY_FAIL);                 // header
  EXPECT_EQ(verify(image, validated, 50 * 1024), Result::VERIFY_FAIL);         // segment data
  EXPECT_EQ(verify(image, validated, image.size() - 1), Result::VERIFY_FAIL);  // SHA trailer
}

TEST(FirmwareImageCheck, RefusesOneDifferentByte) {
  const auto image = makeImage(1);
  const ImageDigest validated = validatedDigest(image);
  for (const size_t at : {size_t{2}, size_t{40}, size_t{60 * 1024}, image.size() - 40, image.size() - 1}) {
    auto written = image;
    written[at] ^= 0x10;
    EXPECT_EQ(verify(written, validated), Result::VERIFY_FAIL) << "byte " << at;
  }
}

TEST(FirmwareImageCheck, RefusesAShortRead) {
  const auto image = makeImage(1);
  const ImageDigest validated = validatedDigest(image);
  EXPECT_EQ(verify(image, validated, SIZE_MAX, 10), Result::VERIFY_FAIL);
  EXPECT_EQ(verify(image, validated, SIZE_MAX, 41 * 1024 + 5), Result::VERIFY_FAIL);
  auto truncated = image;
  truncated.resize(image.size() - 16);
  EXPECT_EQ(verify(truncated, validated), Result::VERIFY_FAIL);
}

TEST(FirmwareImageCheck, RefusesAnotherValidImage) {
  const auto image = makeImage(1);
  const auto other = makeImage(2);
  FaultySource otherSource{other};
  ASSERT_EQ(firmware_flash::validateImage(otherSource, kSlot, kChipId), Result::OK);
  flashLogs.clear();
  EXPECT_EQ(verify(other, validatedDigest(image)), Result::VERIFY_FAIL);
  ASSERT_FALSE(flashLogs.empty());
  EXPECT_NE(flashLogs.back().find("differs from the validated one"), std::string::npos);
}

TEST(FirmwareImageCheck, DigestCoversImagesWithoutAHashTrailer) {
  // Two bytes changed by the same mask keep the XOR checksum: only the digest tells.
  const auto image = makeImage(1, /*hashAppended=*/false);
  const ImageDigest validated = validatedDigest(image);
  auto written = image;
  written[firmware_flash::HEADER_SIZE + firmware_flash::SEG_HEADER_SIZE + 10] ^= 0x44;
  written[firmware_flash::HEADER_SIZE + firmware_flash::SEG_HEADER_SIZE + 20] ^= 0x44;
  FaultySource stillValid{written};
  ASSERT_EQ(firmware_flash::validateImage(stillValid, kSlot, kChipId), Result::OK);
  EXPECT_EQ(verify(written, validated), Result::VERIFY_FAIL);
  EXPECT_EQ(verify(image, validated), Result::OK);
}

TEST(FirmwareImageCheck, RefusesAWrittenImageForAnotherBoard) {
  const auto image = makeImage(1, true, "CROSSPOINT-BOARD-V1:eego_a4;");
  const ImageDigest validated = validatedDigest(image);
  EXPECT_EQ(verify(image, validated), Result::OK);
  EXPECT_EQ(verify(makeImage(1, true, "CROSSPOINT-BOARD-V1:metalio-4;"), validated), Result::VERIFY_FAIL);
}

TEST(FirmwareImageCheck, RefusesWithoutAValidatedImage) {
  EXPECT_EQ(verify(makeImage(1), ImageDigest{}), Result::VERIFY_FAIL);
}

}  // namespace
