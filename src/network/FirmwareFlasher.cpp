#include "FirmwareFlasher.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <spi_flash_mmap.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

#include "BootImageSwitch.h"
#include "FirmwareBoardTag.h"
#include "FirmwareVersionTag.h"
#include "OtaBootSwitch.h"
#include "util/DataFolderMigration.h"

namespace firmware_flash {

namespace {
constexpr size_t SEC = SPI_FLASH_SEC_SIZE;  // 4 KiB
constexpr size_t BLK = 64 * 1024;           // 64 KiB block-erase granularity
}  // namespace

uint16_t runningPartitionChipId() {
  // Reading SPI flash is relatively expensive; the running image is immutable,
  // so cache its chip ID once per boot.
  static const uint16_t cached = [] {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running == nullptr) return static_cast<uint16_t>(0xFFFF);

    uint16_t chipId = 0xFFFF;
    if (esp_partition_read(running, 12, &chipId, sizeof(chipId)) != ESP_OK) {
      return static_cast<uint16_t>(0xFFFF);
    }
    return chipId;
  }();
  return cached;
}

namespace {
// An app partition read as a file: fileSize() is the length of the image it holds, from
// its segment table, so validateImage() checks exactly the bytes the bootloader would.
class PartitionSource {
 public:
  PartitionSource(const esp_partition_t* partition, version_tag::Scanner* versions)
      : partition(partition), versions(versions), length(measure()) {}
  int read(uint8_t* out, size_t want) {
    if (position + want > length) want = length > position ? length - position : 0;
    if (want == 0) return 0;
    if (esp_partition_read(partition, position, out, want) != ESP_OK) return -1;
    // validateImage() reads every byte once, in order: the version tag is found on the way.
    if (versions) versions->feed(out, want);
    position += want;
    return static_cast<int>(want);
  }
  bool seek(size_t to) {
    if (to > length) return false;
    position = to;
    return true;
  }
  size_t fileSize() const { return length; }

 private:
  const esp_partition_t* partition;
  version_tag::Scanner* versions;
  size_t position = 0;
  size_t length;

  // Walks the segment headers only. A table that runs past the slot gives the slot size,
  // which validateImage() then rejects.
  size_t measure() const {
    uint8_t header[HEADER_SIZE];
    if (esp_partition_read(partition, 0, header, HEADER_SIZE) != ESP_OK) return 0;
    if (header[0] != ESP_IMAGE_MAGIC) return partition->size;
    size_t pos = HEADER_SIZE;
    for (uint8_t i = 0; i < header[1]; i++) {
      uint8_t segHdr[SEG_HEADER_SIZE];
      if (pos + SEG_HEADER_SIZE > partition->size ||
          esp_partition_read(partition, pos, segHdr, SEG_HEADER_SIZE) != ESP_OK) {
        return partition->size;
      }
      uint32_t dataLen;
      std::memcpy(&dataLen, segHdr + 4, sizeof(dataLen));
      pos += SEG_HEADER_SIZE;
      if (dataLen > partition->size - pos) return partition->size;
      pos += dataLen;
    }
    const size_t total = ((pos + 16) & ~static_cast<size_t>(15)) + (header[23] != 0 ? SHA_TRAILER : 0);
    return total > partition->size ? partition->size : total;
  }
};
}  // namespace

Result validateOpenImageFile(HalFile& file, size_t partitionSize, ImageDigest* digest) {
  return validateImage(file, partitionSize, runningPartitionChipId(), digest);
}

const esp_partition_t* otherAppPartition() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (!running || !other || other == running) return nullptr;
  return other;
}

Result validatePartitionImage(const esp_partition_t* partition, PartitionVersion* version) {
  if (!partition) return Result::NO_PARTITION;
  version_tag::Scanner versions;
  PartitionSource source(partition, &versions);
  if (source.fileSize() == 0) {
    LOG_ERR("FLASH", "slot %s: header read failed", partition->label);
    return Result::READ_FAIL;
  }
  const Result result = validateImage(source, partition->size, runningPartitionChipId());
  if (version) {
    snprintf(version->name, sizeof(version->name), "%s", versions.version());
    version->sameAsRunning = versions.sameAsRunning();
    version->knowsDataFolder = versions.knowsDataFolder();
  }
  LOG_INF("FLASH", "slot %s image=%u bytes version=%s: %s", partition->label, static_cast<unsigned>(source.fileSize()),
          versions.found() ? versions.version() : "-", resultName(result));
  return result;
}

// Every image installed (OTA, SD update, rescue, other-slot rollback) becomes the boot
// image here, in the order of BootImageSwitch.h.
static Result switchBootImage(const esp_partition_t* dest, const bool knowsDataFolder) {
  static constexpr BootSwitchSteps kSteps = {
      data_folders::prepareForImage,
      [](const void* image) { return ota_boot::switchTo(static_cast<const esp_partition_t*>(image)); },
      data_folders::restoreAfterCancelledInstall,
  };
  switch (runBootSwitch(dest, knowsDataFolder, kSteps)) {
    case BootSwitchOutcome::DataLayoutFailed:
      LOG_ERR("FLASH", "old data layout not restored: %s left as is", dest->label);
      return Result::DATA_LAYOUT_FAIL;
    case BootSwitchOutcome::SwitchFailed:
      LOG_ERR("FLASH", "otadata switch to %s failed", dest->label);
      return Result::OTADATA_FAIL;
    case BootSwitchOutcome::Switched:
      break;
  }
  LOG_INF("FLASH", "next boot from %s", dest->label);
  return Result::OK;
}

Result bootOtherPartition() {
  const esp_partition_t* other = otherAppPartition();
  PartitionVersion version;
  const Result result = validatePartitionImage(other, &version);
  if (result != Result::OK) return result;
  return switchBootImage(other, version.knowsDataFolder);
}

Result validateImageFile(const char* sdPath, size_t partitionSize) {
  HalFile file;
  if (!Storage.openFileForRead("FLASH", sdPath, file) || !file) {
    LOG_ERR("FLASH", "validate: open failed: %s", sdPath);
    return Result::OPEN_FAIL;
  }
  const Result result = validateOpenImageFile(file, partitionSize);
  file.close();
  return result;
}

Result flashValidatedFile(HalFile& file, const ImageDigest& validated, ProgressCb onProgress, void* ctx) {
  const esp_partition_t* dest = esp_ota_get_next_update_partition(nullptr);
  if (!dest || dest == esp_ota_get_running_partition()) {
    LOG_ERR("FLASH", "no next-update partition");
    return Result::NO_PARTITION;
  }

  const size_t firmwareSize = file.fileSize();
  LOG_INF("FLASH", "open image size=%u dest=%s @0x%x partsize=%u", static_cast<unsigned>(firmwareSize), dest->label,
          static_cast<unsigned>(dest->address), static_cast<unsigned>(dest->size));
  if (!file.seek(0)) {
    LOG_ERR("FLASH", "seek before flash failed");
    return Result::READ_FAIL;
  }

  auto buffer = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[CHUNK]);
  if (!buffer) {
    LOG_ERR("FLASH", "OOM");
    return Result::OOM;
  }

  // Interleave erase + write so the progress bar advances 0→100% smoothly
  // rather than stalling for several seconds during a single up-front erase.
  size_t streamPos = 0;
  size_t erasedUpto = 0;
  while (streamPos < firmwareSize) {
    if (streamPos >= erasedUpto) {
      size_t eraseLen = std::min<size_t>(BLK, dest->size - streamPos);
      eraseLen = (eraseLen + SEC - 1) & ~(SEC - 1);
      eraseLen = std::min<size_t>(eraseLen, dest->size - streamPos);
      if (esp_partition_erase_range(dest, streamPos, eraseLen) != ESP_OK) {
        LOG_ERR("FLASH", "erase @%u (len=%u) failed", static_cast<unsigned>(streamPos),
                static_cast<unsigned>(eraseLen));
        return Result::ERASE_FAIL;
      }
      erasedUpto = streamPos + eraseLen;
    }

    const size_t want = std::min<size_t>(CHUNK, firmwareSize - streamPos);
    const int read = file.read(buffer.get(), want);
    if (read <= 0 || static_cast<size_t>(read) != want) {
      LOG_ERR("FLASH", "read @%u: got=%d want=%u", static_cast<unsigned>(streamPos), read, static_cast<unsigned>(want));
      return Result::READ_FAIL;
    }
    if (esp_partition_write(dest, streamPos, buffer.get(), want) != ESP_OK) {
      LOG_ERR("FLASH", "write @%u failed", static_cast<unsigned>(streamPos));
      return Result::WRITE_FAIL;
    }
    streamPos += want;
    if (onProgress) onProgress(streamPos, firmwareSize, ctx);
    delay(1);
  }
  // The validation pass's 4 KiB buffer replaces this one: the peak stays one chunk.
  buffer.reset();

  // Newt audit n° 3: read the slot back before anything else changes. Until the switch,
  // the running image stays selected and its data folders untouched.
  const unsigned long verifyStart = millis();
  version_tag::Scanner versions;  // does the image use the single data folder?
  PartitionSource written(dest, &versions);
  const Result verified = verifyWrittenImage(written, dest->size, runningPartitionChipId(), validated);
  LOG_INF("FLASH", "read back %s: %u bytes in %lu ms: %s", dest->label, static_cast<unsigned>(written.fileSize()),
          millis() - verifyStart, resultName(verified));
  if (verified != Result::OK) return verified;
  return switchBootImage(dest, versions.knowsDataFolder());
}

Result flashFromSdPath(const char* sdPath, ProgressCb onProgress, void* ctx) {
  // Resolve destination first so validation can enforce the OTA partition
  // limit before the same open file is used for the write pass.
  const esp_partition_t* dest = esp_ota_get_next_update_partition(nullptr);
  if (!dest || dest == esp_ota_get_running_partition()) {
    LOG_ERR("FLASH", "no next-update partition");
    return Result::NO_PARTITION;
  }

  HalFile file;
  if (!Storage.openFileForRead("FLASH", sdPath, file) || !file) {
    LOG_ERR("FLASH", "open failed: %s", sdPath);
    return Result::OPEN_FAIL;
  }

  ImageDigest validated;
  const Result validateRes = validateOpenImageFile(file, dest->size, &validated);
  if (validateRes != Result::OK) {
    LOG_ERR("FLASH", "image validation failed: %s", resultName(validateRes));
    file.close();
    return validateRes;
  }
  const Result result = flashValidatedFile(file, validated, onProgress, ctx);
  file.close();
  return result;
}

}  // namespace firmware_flash
