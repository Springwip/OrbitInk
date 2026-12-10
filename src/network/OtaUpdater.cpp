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
#include <strings.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "AppVersion.h"
#include "FirmwareFlasher.h"
#include "FirmwareVersion.h"
#include "OtaUpdater.h"
#include "esp_http_client.h"
#include "esp_ota_ops.h"
#include "mbedtls/sha256.h"
#include "network/HttpDownloader.h"
#include "network/WifiPowerSaveGuard.h"
#include "util/UrlUtils.h"

// A build given CROSSINK_OTA_TOKEN gets it from a header in the build directory, never on
// the compiler command line (scripts/git_branch.py, inject_ota_token).
#ifdef CROSSINK_OTA_TOKEN_HEADER
#include "OtaToken.generated.h"
#endif

namespace {
#ifndef CROSSINK_OTA_RELEASE_URL
#define CROSSINK_OTA_RELEASE_URL "https://api.github.com/repos/uxjulia/CrossInk/releases/latest"
#endif

// GitHub's /releases/latest never returns a pre-release, so a check that also wants release
// candidates reads the newest few releases instead and keeps the highest version. GitHub
// lists releases newest first, so the highest sits near the top; each one listed costs
// about 12 KB of response.
#ifndef CROSSINK_OTA_RELEASE_LIST_URL
#define CROSSINK_OTA_RELEASE_LIST_URL "https://api.github.com/repos/uxjulia/CrossInk/releases?per_page=5"
#endif

constexpr char latestReleaseUrl[] = CROSSINK_OTA_RELEASE_URL;
constexpr char releaseListUrl[] = CROSSINK_OTA_RELEASE_LIST_URL;

#ifdef CROSSINK_FIRMWARE_DEVICE_TYPE
constexpr char firmwareAssetStem[] = "firmware-" CROSSINK_FIRMWARE_DEVICE_TYPE;
constexpr char firmwareAssetName[] = "firmware-" CROSSINK_FIRMWARE_DEVICE_TYPE ".bin";
#else
constexpr char firmwareAssetStem[] = "firmware";
constexpr char firmwareAssetName[] = "firmware.bin";
#endif

constexpr char binSuffix[] = ".bin";
constexpr size_t OTA_PROGRESS_UPDATE_BYTES = 64 * 1024;
constexpr size_t OTA_HASH_CHUNK = 4096;
constexpr char OTA_STAGE_DIR[] = "/.crosspoint";
constexpr char OTA_STAGE_PATH[] = "/.crosspoint/ota-update.bin";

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

/*
 * When esp_crt_bundle.h included, it is pointing wrong header file
 * which is something under WifiClientSecure because of our framework based on arduno platform.
 * To manage this obstacle, don't include anything, just extern and it will point correct one.
 */
extern "C" {
extern esp_err_t esp_crt_bundle_attach(void* conf);
}

size_t totalBytesReceived = 0;

// GitHub answers a private repository's release requests 404 when the request carries no
// token or one that cannot read it, 401 for a token it no longer accepts and 403 when it
// refuses the caller (rate limit, revoked access). Logs what to look at and returns true for
// those. The token itself is never logged.
bool isGithubAccessDenied(const char* request, const int status) {
  if (status != 401 && status != 403 && status != 404) return false;
#ifdef CROSSINK_OTA_TOKEN
  LOG_ERR("OTA", "%s answered HTTP %d: the update token may have expired or lost access to the releases%s", request,
          status, status == 404 ? ", or nothing is published" : "");
#else
  LOG_ERR("OTA", "%s answered HTTP %d: this build has no update token, or nothing is published", request, status);
#endif
  return true;
}

// What every GitHub API request sends. With a token, the request authenticates and pins the
// API version; without one it is the anonymous request this firmware always made.
esp_err_t setGithubRequestHeaders(esp_http_client_handle_t client, const char* accept) {
  esp_err_t err = esp_http_client_set_header(client, "User-Agent", AppVersion::userAgent());
#ifdef CROSSINK_OTA_TOKEN
  if (err == ESP_OK) err = esp_http_client_set_header(client, "Authorization", "Bearer " CROSSINK_OTA_TOKEN);
  if (err == ESP_OK) err = esp_http_client_set_header(client, "Accept", accept);
  if (err == ESP_OK) err = esp_http_client_set_header(client, "X-GitHub-Api-Version", "2022-11-28");
#else
  (void)accept;
#endif
  return err;
}

#ifdef CROSSINK_OTA_TOKEN
// A signed asset address runs to about 600-1200 characters; anything longer is refused.
constexpr size_t OTA_SIGNED_URL_CAPACITY = 2048;

struct LocationCapture {
  char* value = nullptr;
  size_t capacity = 0;
  bool tooLong = false;
};

// esp_http_client hands response headers to the event handler only; it keeps none of them.
esp_err_t asset_location_event_handler(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_HEADER || event->header_key == nullptr || event->header_value == nullptr) {
    return ESP_OK;
  }
  if (strcasecmp(event->header_key, "Location") != 0) return ESP_OK;

  auto* capture = static_cast<LocationCapture*>(event->user_data);
  const size_t length = strlen(event->header_value);
  if (length >= capture->capacity) {
    capture->tooLong = true;
    return ESP_OK;
  }
  memcpy(capture->value, event->header_value, length + 1);
  return ESP_OK;
}

// True when `url` is HTTPS on the host the release check itself talks to. The token only
// ever goes there, whatever address a release answer names.
bool isOnReleaseApiHost(const char* url) {
  constexpr size_t schemeLength = sizeof("https://") - 1;
  if (!startsWith(latestReleaseUrl, "https://")) return false;
  const char* hostEnd = strchr(latestReleaseUrl + schemeLength, '/');
  if (hostEnd == nullptr) return false;
  // Through the '/' that ends the host, so "api.github.com.example" does not pass.
  return strncmp(url, latestReleaseUrl, static_cast<size_t>(hostEnd - latestReleaseUrl) + 1) == 0;
}

enum class AssetLocation {
  SIGNED_URL,  // `downloadUrl` holds a short-lived address that needs no credentials.
  DIRECT,      // GitHub serves the bytes from the asset address itself, to an authenticated GET.
  DENIED,
  FAILED,
  OOM,
};

// A private repository's asset is fetched in two steps: an authenticated GET on its API
// address, which GitHub answers 302 with a signed address on its storage host, then a plain
// GET there. The storage host rejects a request that still carries the Authorization header,
// so the redirect is not followed here: the Location is read, this connection is closed and
// everything it allocated is freed before the download opens its own.
AssetLocation resolveAssetDownloadUrl(const std::string& assetApiUrl, std::string& downloadUrl) {
  if (!isOnReleaseApiHost(assetApiUrl.c_str())) {
    LOG_ERR("OTA", "Refusing to send the update token to %s", UrlUtils::forLog(assetApiUrl).c_str());
    return AssetLocation::FAILED;
  }

  // Fallible and gone when this function returns; the handshake below needs the heap more.
  auto location = makeUniqueNoThrow<char[]>(OTA_SIGNED_URL_CAPACITY);
  if (!location) {
    LOG_ERR("OTA", "OOM for the asset redirect (%zu bytes)", OTA_SIGNED_URL_CAPACITY);
    return AssetLocation::OOM;
  }
  location[0] = '\0';
  LocationCapture capture;
  capture.value = location.get();
  capture.capacity = OTA_SIGNED_URL_CAPACITY;

  esp_http_client_config_t config = {};
  config.url = assetApiUrl.c_str();
  config.event_handler = asset_location_event_handler;
  config.user_data = &capture;
  // Same sizes as the release check: 4096 for GitHub's response headers, and a request of
  // about 600 bytes with the longest token in 1024.
  config.buffer_size = 4096;
  config.buffer_size_tx = 1024;
  config.disable_auto_redirect = true;
  config.crt_bundle_attach = esp_crt_bundle_attach;

  LOG_INF("OTA", "Resolving firmware asset: heap=%u maxAlloc=%u", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (!client) {
    LOG_ERR("OTA", "HTTP Client Handle Failed");
    return AssetLocation::FAILED;
  }

  esp_err_t err = setGithubRequestHeaders(client, "application/octet-stream");
  // open + fetch_headers stops after the response headers: no redirect is followed and no
  // body is read, whatever the answer.
  if (err == ESP_OK) err = esp_http_client_open(client, 0);
  int status = 0;
  if (err == ESP_OK) {
    if (esp_http_client_fetch_headers(client) < 0) err = ESP_FAIL;
    status = esp_http_client_get_status_code(client);
  }
  // Closes the connection and frees the TLS session and both buffers.
  esp_http_client_cleanup(client);
  if (err != ESP_OK) {
    LOG_ERR("OTA", "Asset request failed: %s", esp_err_to_name(err));
    return AssetLocation::FAILED;
  }

  if (isGithubAccessDenied("Asset request", status)) return AssetLocation::DENIED;
  if (status == 200) return AssetLocation::DIRECT;
  if (status != 302 && status != 301 && status != 307 && status != 308) {
    LOG_ERR("OTA", "Asset request answered HTTP %d", status);
    return AssetLocation::FAILED;
  }
  if (capture.tooLong || !startsWith(location.get(), "https://")) {
    LOG_ERR("OTA", "Asset redirect has no usable Location (%s)", capture.tooLong ? "too long" : "missing or not HTTPS");
    return AssetLocation::FAILED;
  }

  // The one copy the download needs; the query string is the signature, so it is not logged.
  downloadUrl.assign(location.get());
  LOG_INF("OTA", "Firmware asset is at %s (%zu-character address)", UrlUtils::forLog(downloadUrl).c_str(),
          downloadUrl.size());
  return AssetLocation::SIGNED_URL;
}
#endif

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
void keepNewestListedRelease(void* ctx, const ReleaseJsonParser::Release& release) {
  auto* newest = static_cast<ReleaseJsonParser::Release*>(ctx);
  if (!firmware_version::isComparable(release.tagName)) {
    LOG_DBG("OTA", "Skipping listed release %s: its tag is not a version", release.tagName);
    return;
  }
  if (newest->tagFound && firmware_version::compare(release.tagName, newest->tagName) <= 0) return;
  *newest = release;
}

esp_err_t release_manifest_event_handler(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
  if (event->data_len <= 0) return ESP_OK;

  auto* parser = static_cast<ReleaseJsonParser*>(event->user_data);
  if (parser == nullptr) {
    LOG_ERR("OTA", "HTTP client parser missing");
    return ESP_ERR_INVALID_ARG;
  }

  totalBytesReceived += static_cast<size_t>(event->data_len);
  parser->feed(static_cast<const char*>(event->data), event->data_len);
  return ESP_OK;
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

  esp_err_t esp_err;
  ReleaseJsonParser releaseParser(isMatchingFirmwareAssetName, newestListed ? keepNewestListedRelease : nullptr,
                                  newestListed.get());

  esp_http_client_config_t client_config = {
      .url = includePrereleases ? releaseListUrl : latestReleaseUrl,
      .event_handler = release_manifest_event_handler,
      // 4096 holds the API response headers; the 32KB body streams through the
      // parser in chunks so RX needn't be larger. TX only carries our GET.
      // Both free before installUpdate, so smaller leaves it less fragmentation.
      .buffer_size = 4096,
      .buffer_size_tx = 1024,
      .user_data = &releaseParser,
      .crt_bundle_attach = esp_crt_bundle_attach,
      .keep_alive_enable = true,
  };

  totalBytesReceived = 0;
  LOG_DBG("OTA", "Checking for update (current: %s, pre-releases: %s)", AppVersion::version(),
          includePrereleases ? "yes" : "no");

  esp_http_client_handle_t client_handle = esp_http_client_init(&client_config);
  if (!client_handle) {
    LOG_ERR("OTA", "HTTP Client Handle Failed");
    return INTERNAL_UPDATE_ERROR;
  }

  esp_err = setGithubRequestHeaders(client_handle, "application/vnd.github+json");
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_http_client_set_header Failed : %s", esp_err_to_name(esp_err));
    esp_http_client_cleanup(client_handle);
    return INTERNAL_UPDATE_ERROR;
  }

  esp_err = esp_http_client_perform(client_handle);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_http_client_perform Failed : %s", esp_err_to_name(esp_err));
    esp_http_client_cleanup(client_handle);
    return HTTP_ERROR;
  }

  const int releaseStatus = esp_http_client_get_status_code(client_handle);
  esp_err = esp_http_client_cleanup(client_handle);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_http_client_cleanup Failed : %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  LOG_DBG("OTA", "Response received: HTTP %d, %zu bytes total", releaseStatus, totalBytesReceived);
  // GitHub's error answers are JSON objects without a tag: name the cause here instead of
  // reporting a release that could not be parsed.
  if (isGithubAccessDenied("Release check", releaseStatus)) return releaseStatus == 404 ? NO_UPDATE : HTTP_ERROR;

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

#ifdef CROSSINK_OTA_TOKEN
  // browser_download_url does not take a token: with one, the asset is fetched through its
  // API address (installUpdate resolves it into a signed download address).
  if (release->firmwareApiUrl[0] == '\0') {
    LOG_ERR("OTA", "Release %s gives no API address for its %s asset", latestVersion.c_str(), firmwareAssetStem);
    return JSON_PARSE_ERROR;
  }
  otaUrl = release->firmwareApiUrl;
#else
  otaUrl = release->firmwareUrl;
#endif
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
  // wolfSSL currently has no CA bundle, so only use it when the trusted release
  // manifest supplied a digest that pins the firmware bytes. Older HTTPS
  // releases without a digest retain the verified esp_http_client path.
  if (hasManifestSha256) downloadOptions.transport = HttpDownloader::Transport::WOLFSSL;
#ifdef CROSSINK_OTA_TOKEN
  // otaUrl is the asset's API address. Ask GitHub for the signed address behind it first;
  // that request is over and its buffers are freed before the download below starts.
  std::string signedUrl;
  const AssetLocation assetLocation = resolveAssetDownloadUrl(otaUrl, signedUrl);
  if (assetLocation == AssetLocation::OOM) return OOM_ERROR;
  if (assetLocation == AssetLocation::DENIED || assetLocation == AssetLocation::FAILED) return HTTP_ERROR;
  if (isCancellationRequested()) return CANCELLED_ERROR;
  // GitHub may also serve the asset itself instead of redirecting. That download carries the
  // token, so it goes over the certificate-checked transport; HttpDownloader sends these
  // headers to the asset's own origin only, never to a host it is redirected to.
  std::vector<HttpDownloader::Header> directHeaders;
  if (assetLocation == AssetLocation::DIRECT) {
    directHeaders = {{"Authorization", "Bearer " CROSSINK_OTA_TOKEN}, {"Accept", "application/octet-stream"}};
    downloadOptions.headers = &directHeaders;
    downloadOptions.transport = HttpDownloader::Transport::ESP_HTTP;
  }
  const std::string& downloadUrl = assetLocation == AssetLocation::DIRECT ? otaUrl : signedUrl;
#else
  const std::string& downloadUrl = otaUrl;
#endif
  LOG_INF("OTA", "Staging firmware download: url=%s heap=%u maxAlloc=%u", UrlUtils::forLog(downloadUrl).c_str(),
          ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  const auto transferResult = HttpDownloader::downloadToFile(
      downloadUrl, OTA_STAGE_PATH,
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

  const auto validationResult = firmware_flash::validateOpenImageFile(stagedFile, updatePartition->size);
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
      stagedFile,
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
