#ifdef SIMULATOR
#include "OtaUpdater.h"

bool OtaUpdater::isUpdateNewer() const { return false; }
const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }
OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() { return NO_UPDATE; }
OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback, void*, std::atomic<bool>*) { return NO_UPDATE; }
#else
#include <Arduino.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <ReleaseJsonParser.h>
#include <StoragePaths.h>
#include <strings.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "AppVersion.h"
#include "FirmwareFlasher.h"
#include "FirmwareVersion.h"
#include "OtaUpdater.h"
#include "esp_ota_ops.h"
#include "mbedtls/sha256.h"
#include "network/HttpDownloader.h"
#include "network/OtaReleaseChoice.h"
#include "network/WifiPowerSaveGuard.h"

namespace {
#ifndef ORBITINK_OTA_RELEASE_URL
#define ORBITINK_OTA_RELEASE_URL "https://api.github.com/repos/Springwip/OrbitInk/releases/latest"
#endif

// GitHub's /releases/latest never returns a pre-release, so a check that also wants release
// candidates reads the newest few releases instead and keeps the highest version. GitHub
// lists releases newest first, so the highest sits near the top; each one listed costs
// about 12 KB of response.
#ifndef ORBITINK_OTA_RELEASE_LIST_URL
#define ORBITINK_OTA_RELEASE_LIST_URL "https://api.github.com/repos/Springwip/OrbitInk/releases?per_page=10"
#endif

constexpr char latestReleaseUrl[] = ORBITINK_OTA_RELEASE_URL;
constexpr char releaseListUrl[] = ORBITINK_OTA_RELEASE_LIST_URL;

// Only assets named orbitink-<device>[-<version>].bin are installed. Upstream projects name
// theirs firmware-*.bin, so even a release feed pointed at the wrong repository never
// overwrites OrbitInk with another firmware.
#ifdef ORBITINK_FIRMWARE_DEVICE_TYPE
constexpr char firmwareAssetStem[] = "orbitink-" ORBITINK_FIRMWARE_DEVICE_TYPE;
constexpr char firmwareAssetName[] = "orbitink-" ORBITINK_FIRMWARE_DEVICE_TYPE ".bin";
#else
constexpr char firmwareAssetStem[] = "orbitink";
constexpr char firmwareAssetName[] = "orbitink.bin";
#endif

constexpr char binSuffix[] = ".bin";
constexpr size_t OTA_PROGRESS_UPDATE_BYTES = 64 * 1024;
constexpr size_t OTA_HASH_CHUNK = 4096;
constexpr char OTA_STAGE_DIR[] = ORBITINK_DATA_DIR;
constexpr char OTA_STAGE_PATH[] = ORBITINK_DATA_DIR "/ota-update.bin";

bool startsWith(const char* value, const char* prefix) {
  if (value == nullptr || prefix == nullptr) return false;
  const size_t prefixLength = strlen(prefix);
  return strncmp(value, prefix, prefixLength) == 0;
}

char lowerHex(const uint8_t value) {
  return value < 10 ? static_cast<char>('0' + value) : static_cast<char>('a' + value - 10);
}

char asciiLower(const char c) { return (c >= 'A' && c <= 'F') ? static_cast<char>(c - 'A' + 'a') : c; }

bool isHexChar(const char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

bool isSha256Hex(const char* value) {
  if (value == nullptr || strlen(value) != 64) return false;
  for (size_t i = 0; i < 64; ++i) {
    if (!isHexChar(value[i])) return false;
  }
  return true;
}

bool sha256Matches(const uint8_t digest[32], const char* expectedHex) {
  if (!isSha256Hex(expectedHex)) return false;

  for (size_t i = 0; i < 32; ++i) {
    const char high = lowerHex((digest[i] >> 4) & 0x0F);
    const char low = lowerHex(digest[i] & 0x0F);
    if (high != asciiLower(expectedHex[i * 2]) || low != asciiLower(expectedHex[i * 2 + 1])) return false;
  }
  return true;
}

bool isHttpUrl(const std::string& url) { return url.rfind("http://", 0) == 0; }

bool endsWith(const char* value, const char* suffix) {
  if (value == nullptr || suffix == nullptr) return false;
  const size_t valueLength = strlen(value);
  const size_t suffixLength = strlen(suffix);
  if (suffixLength > valueLength) return false;
  return strcmp(value + valueLength - suffixLength, suffix) == 0;
}

bool isMatchingFirmwareAssetName(const char* assetName) {
  if (assetName == nullptr) return false;
  if (strcmp(assetName, firmwareAssetName) == 0) return true;
  if (!startsWith(assetName, firmwareAssetStem)) return false;
  if (assetName[strlen(firmwareAssetStem)] != '-') return false;
  return endsWith(assetName, binSuffix);
}

struct OtaInstallContext {
  size_t* processedSize = nullptr;
  size_t totalSize = 0;
  size_t lastProgressBytes = 0;
  int lastReportedPct = -1;
  OtaUpdater::ProgressCallback onProgress = nullptr;
  void* progressCtx = nullptr;
};

// Visits each release of a GET /releases list and keeps, in `ctx`, the newest one this
// device's firmware can be ordered against. On a tie the earlier, more recent entry stays.
// The channel's lowest release kind for the list being parsed (set by checkForUpdate(),
// which runs one check at a time).
int listedMinimumRank = firmware_version::RANK_ALPHA;

void keepNewestListedRelease(void* ctx, const ReleaseJsonParser::Release& release) {
  ota_release::keepNewest(*static_cast<ReleaseJsonParser::Release*>(ctx), release, listedMinimumRank);
}

void notifyOtaProgress(OtaInstallContext* ctx, const bool force) {
  if (ctx == nullptr || ctx->onProgress == nullptr || ctx->processedSize == nullptr || ctx->totalSize == 0) return;

  const size_t processed = *ctx->processedSize;
  const int pct = static_cast<int>(static_cast<uint64_t>(processed) * 100 / ctx->totalSize);
  if (force || pct != ctx->lastReportedPct || processed - ctx->lastProgressBytes >= OTA_PROGRESS_UPDATE_BYTES) {
    ctx->lastReportedPct = pct;
    ctx->lastProgressBytes = processed;
    ctx->onProgress(ctx->progressCtx);
  }
}

enum class StagedHashResult {
  OK,
  OPEN_FAIL,
  OOM,
  READ_FAIL,
  MISMATCH,
};

// The OTA manifest digest covers the entire staged file, while
// validateImageFile() checks the ESP image's own integrity trailer. Keep both
// checks: the manifest pins the downloaded release before the flasher can
// erase the destination partition.
StagedHashResult verifyStagedHash(HalFile& file, const char* expectedHex, size_t* stagedSize) {
  if (!file.seek(0)) {
    LOG_ERR("OTA", "Failed to seek staged firmware before hashing");
    return StagedHashResult::READ_FAIL;
  }

  const size_t size = file.fileSize();
  if (stagedSize != nullptr) *stagedSize = size;

  // One 4 KiB buffer is required to hash the file without a whole-image
  // allocation; it is released before the firmware flasher allocates its own
  // chunk buffer.
  auto buffer = makeUniqueNoThrow<uint8_t[]>(OTA_HASH_CHUNK);
  if (!buffer) {
    LOG_ERR("OTA", "OOM hashing staged firmware (%zu-byte buffer)", OTA_HASH_CHUNK);
    return StagedHashResult::OOM;
  }

  mbedtls_sha256_context shaCtx;
  mbedtls_sha256_init(&shaCtx);
  mbedtls_sha256_starts(&shaCtx, /*is224=*/0);
  size_t remaining = size;
  while (remaining > 0) {
    const size_t want = std::min(remaining, OTA_HASH_CHUNK);
    const int read = file.read(buffer.get(), want);
    if (read <= 0 || static_cast<size_t>(read) != want) {
      LOG_ERR("OTA", "Failed hashing staged firmware after %zu/%zu bytes", size - remaining, size);
      mbedtls_sha256_free(&shaCtx);
      return StagedHashResult::READ_FAIL;
    }
    mbedtls_sha256_update(&shaCtx, buffer.get(), want);
    remaining -= want;
  }

  uint8_t digest[32];
  mbedtls_sha256_finish(&shaCtx, digest);
  mbedtls_sha256_free(&shaCtx);
  if (!file.seek(0)) {
    LOG_ERR("OTA", "Failed to rewind staged firmware after hashing");
    return StagedHashResult::READ_FAIL;
  }
  return sha256Matches(digest, expectedHex) ? StagedHashResult::OK : StagedHashResult::MISMATCH;
}

}  // namespace

OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() {
  WifiPowerSaveGuard wifiPowerSaveGuard;

  updateAvailable = false;
  latestVersion.clear();
  otaUrl.clear();
  otaSha256.clear();
  otaSize = 0;
  processedSize = 0;
  totalSize = 0;

  // The newest listed release lives on the heap, not next to the parser: an OTA launched at
  // boot checks inside setup()'s frames, on the 8 KB loop stack the TLS handshake also uses
  // (OtaUpdateActivity::onEnter). Value-initialised, so it starts with nothing found.
  std::unique_ptr<ReleaseJsonParser::Release> newestListed;
  if (includePrereleases) {
    newestListed = makeUniqueNoThrow<ReleaseJsonParser::Release>();
    if (!newestListed) {
      LOG_ERR("OTA", "OOM for the release list check (%zu bytes)", sizeof(ReleaseJsonParser::Release));
      return OOM_ERROR;
    }
  }

  listedMinimumRank = minimumReleaseRank;
  ReleaseJsonParser releaseParser(isMatchingFirmwareAssetName, newestListed ? keepNewestListedRelease : nullptr,
                                  newestListed.get());

  LOG_DBG("OTA", "Checking for update (current: %s, pre-releases: %s, from rank %d)", AppVersion::version(),
          includePrereleases ? "yes" : "no", minimumReleaseRank);

  const auto fetched = HttpDownloader::streamUrl(includePrereleases ? releaseListUrl : latestReleaseUrl,
                                                 [&releaseParser](const uint8_t* data, const size_t size) {
                                                   releaseParser.feed(reinterpret_cast<const char*>(data), size);
                                                   return true;
                                                 });
  // GitHub answers /releases/latest with 404 while the repository has published only
  // pre-releases: on Stable that means "no final release yet", not a failed check.
  const int httpStatus = HttpDownloader::lastHttpStatus;
  if (fetched != HttpDownloader::OK && (httpStatus == 0 || httpStatus == 200)) {
    LOG_ERR("OTA", "Release check failed: no complete answer");
    return HTTP_ERROR;
  }
  switch (ota_release::classify(httpStatus, includePrereleases)) {
    case ota_release::Answer::Release:
      break;
    case ota_release::Answer::NoFinalRelease:
      LOG_INF("OTA", "No final release published yet (HTTP 404 on the latest release)");
      return NO_FINAL_RELEASE;
    case ota_release::Answer::Failed:
      // A rate limit (403, 429) or a server error is a failed check, never a release to parse.
      LOG_ERR("OTA", "Release check failed: HTTP %d", httpStatus);
      return HTTP_ERROR;
  }

  // A list leaves the parser on its last release; the one to offer is the newest kept above.
  // Any other answer to the list request (GitHub's rate-limit message, say) is an object and
  // fails below the way it does for /releases/latest.
  const ReleaseJsonParser::Release* release = &releaseParser.release();
  if (releaseParser.isReleaseList()) {
    if (!newestListed || !newestListed->tagFound) {
      LOG_ERR("OTA", "No listed release offers a %s asset", firmwareAssetStem);
      return NO_UPDATE;
    }
    release = newestListed.get();
  }
  LOG_DBG("OTA", "Parser results: list=%s tag=%s firmware=%s", releaseParser.isReleaseList() ? "yes" : "no",
          release->tagFound ? "yes" : "no", release->firmwareFound ? "yes" : "no");

  if (!release->tagFound) {
    LOG_ERR("OTA", "No tag_name in release JSON");
    return JSON_PARSE_ERROR;
  }

  latestVersion = release->tagName;

  if (!release->firmwareFound) {
    LOG_ERR("OTA", "No matching %s asset found for release %s", firmwareAssetStem, latestVersion.c_str());
    return NO_UPDATE;
  }

  otaUrl = release->firmwareUrl;
  otaSha256 = release->firmwareSha256;
  otaSize = release->firmwareSize;
  totalSize = otaSize;
  updateAvailable = true;

  LOG_DBG("OTA", "Found update: tag=%s size=%zu sha256=%s", latestVersion.c_str(), otaSize,
          otaSha256.empty() ? "missing" : "present");
  LOG_DBG("OTA", "Firmware URL: %s", otaUrl.c_str());
  return OK;
}

bool OtaUpdater::isUpdateNewer() const {
  if (!updateAvailable || latestVersion.empty() || latestVersion == AppVersion::version()) {
    return false;
  }

  const int comparison = firmware_version::compare(latestVersion.c_str(), AppVersion::version());
  LOG_DBG("OTA", "Version comparison latest=%s current=%s result=%d", latestVersion.c_str(), AppVersion::version(),
          comparison);
  return comparison > 0;
}

const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }

OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback onProgress, void* ctx,
                                                      std::atomic<bool>* cancelRequested) {
  const auto isCancellationRequested = [cancelRequested]() -> bool {
    return cancelRequested != nullptr && cancelRequested->load(std::memory_order_relaxed);
  };

  if (!isUpdateNewer()) {
    return UPDATE_OLDER_ERROR;
  }

  if (isCancellationRequested()) {
    return CANCELLED_ERROR;
  }
  const bool hasManifestSha256 = isSha256Hex(otaSha256.c_str());
  if (!otaSha256.empty() && !hasManifestSha256) {
    LOG_ERR("OTA", "Refusing firmware with invalid manifest sha256");
    return JSON_PARSE_ERROR;
  }
  if (isHttpUrl(otaUrl) && !hasManifestSha256) {
    LOG_ERR("OTA", "Refusing HTTP firmware URL without manifest sha256");
    return JSON_PARSE_ERROR;
  }

  processedSize = 0;

  const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(nullptr);
  if (updatePartition == nullptr || updatePartition == esp_ota_get_running_partition()) {
    LOG_ERR("OTA", "No OTA update partition found");
    return INTERNAL_UPDATE_ERROR;
  }

  if (otaSize > 0 && otaSize > updatePartition->size) {
    LOG_ERR("OTA", "Firmware too large: %zu > %zu", otaSize, updatePartition->size);
    return INTERNAL_UPDATE_ERROR;
  }
  // OTA reports download and flash as one unit of work, so the progress bar
  // advances monotonically instead of reaching 100% at staging and restarting.
  size_t stagingWork = otaSize;
  totalSize = stagingWork > 0 ? stagingWork * 2 : 0;
  OtaInstallContext installCtx;
  installCtx.processedSize = &processedSize;
  installCtx.totalSize = totalSize;
  installCtx.onProgress = onProgress;
  installCtx.progressCtx = ctx;

  WifiPowerSaveGuard wifiPowerSaveGuard;

  // Keep the image on SD until its chip metadata, integrity trailer, manifest
  // digest, and board tag have all passed validation. In particular, do not
  // erase or write the OTA partition while the tag may still be later in the
  // image's .rodata.
  if (!Storage.ensureDirectoryExists(OTA_STAGE_DIR)) {
    LOG_ERR("OTA", "Failed to create OTA staging directory: %s", OTA_STAGE_DIR);
    return INTERNAL_UPDATE_ERROR;
  }
  Storage.remove(OTA_STAGE_PATH);

  // Avoid a whole-card free-space scan on the loop task. The staging download
  // checks writes; only a complete, validated image can reach the flash step.

  HttpDownloader::DownloadOptions downloadOptions;
  downloadOptions.shouldCancel = isCancellationRequested;
  LOG_INF("OTA", "Staging firmware download: url=%s heap=%u maxAlloc=%u", otaUrl.c_str(), ESP.getFreeHeap(),
          ESP.getMaxAllocHeap());
  const auto transferResult = HttpDownloader::downloadToFile(
      otaUrl, OTA_STAGE_PATH,
      [&](const size_t downloaded, const size_t total) {
        if (stagingWork == 0 && total > 0) {
          stagingWork = total;
          totalSize = stagingWork * 2;
          installCtx.totalSize = totalSize;
        }
        processedSize = downloaded;
        notifyOtaProgress(&installCtx, false);
      },
      nullptr, "", "", std::move(downloadOptions));

  if (transferResult != HttpDownloader::OK) {
    if (transferResult == HttpDownloader::ABORTED || isCancellationRequested()) {
      LOG_INF("OTA", "Update cancelled");
      return CANCELLED_ERROR;
    }
    LOG_ERR("OTA", "Firmware download failed after %zu/%zu bytes", processedSize, totalSize);
    return HTTP_ERROR;
  }

  HalFile stagedFile;
  if (!Storage.openFileForRead("OTA", OTA_STAGE_PATH, stagedFile) || !stagedFile) {
    LOG_ERR("OTA", "Failed to open staged firmware: %s", OTA_STAGE_PATH);
    Storage.remove(OTA_STAGE_PATH);
    return INTERNAL_UPDATE_ERROR;
  }

  size_t stagedSize = stagedFile.fileSize();
  if (hasManifestSha256) {
    const StagedHashResult hashResult = verifyStagedHash(stagedFile, otaSha256.c_str(), &stagedSize);
    if (hashResult == StagedHashResult::MISMATCH) {
      LOG_ERR("OTA", "Firmware sha256 mismatch: expected=%s", otaSha256.c_str());
      stagedFile.close();
      Storage.remove(OTA_STAGE_PATH);
      return HASH_MISMATCH_ERROR;
    }
    if (hashResult != StagedHashResult::OK) {
      stagedFile.close();
      Storage.remove(OTA_STAGE_PATH);
      return hashResult == StagedHashResult::OOM ? OOM_ERROR : INTERNAL_UPDATE_ERROR;
    }
    LOG_INF("OTA", "Firmware sha256 verified");
  }

  if (otaSize > 0 && stagedSize != otaSize) {
    LOG_ERR("OTA", "Firmware size mismatch: got %zu, expected %zu", stagedSize, otaSize);
    stagedFile.close();
    Storage.remove(OTA_STAGE_PATH);
    return INTERNAL_UPDATE_ERROR;
  }

  firmware_flash::ImageDigest validated;
  const auto validationResult = firmware_flash::validateOpenImageFile(stagedFile, updatePartition->size, &validated);
  if (validationResult != firmware_flash::Result::OK) {
    LOG_ERR("OTA", "Staged firmware validation failed: %s", firmware_flash::resultName(validationResult));
    stagedFile.close();
    Storage.remove(OTA_STAGE_PATH);
    if (validationResult == firmware_flash::Result::BAD_CHIP ||
        validationResult == firmware_flash::Result::WRONG_BOARD) {
      return WRONG_DEVICE_ERROR;
    }
    return validationResult == firmware_flash::Result::OOM ? OOM_ERROR : INTERNAL_UPDATE_ERROR;
  }

  // This call is the first operation that can erase/write the OTA partition.
  // The file passed all checks immediately above, including the board tag.
  if (stagingWork == 0) stagingWork = stagedSize;
  processedSize = stagingWork;
  totalSize = stagingWork + stagedSize;
  installCtx.totalSize = totalSize;
  const auto flashResult = firmware_flash::flashValidatedFile(
      stagedFile, validated,
      [](const size_t written, const size_t total, void* context) {
        auto* install = static_cast<OtaInstallContext*>(context);
        const size_t stagingBytes = install->totalSize > total ? install->totalSize - total : 0;
        *install->processedSize = stagingBytes + written;
        notifyOtaProgress(install, false);
      },
      &installCtx);
  stagedFile.close();
  Storage.remove(OTA_STAGE_PATH);
  if (flashResult != firmware_flash::Result::OK) {
    LOG_ERR("OTA", "Firmware flash failed: %s", firmware_flash::resultName(flashResult));
    return flashResult == firmware_flash::Result::OOM ? OOM_ERROR : INTERNAL_UPDATE_ERROR;
  }

  notifyOtaProgress(&installCtx, true);
  LOG_INF("OTA", "Update completed: %zu bytes", processedSize);
  return OK;
}
#endif
