#pragma once

#include "HttpDownloader.h"

// Kept out of AssetDownloadService.h, which stays free of the HAL so the build identity
// checks (scripts/test_build_identity.py) can compile it on the host.
namespace AssetDownloadService {
// Language and hyphenation assets use the certificate-checked transport; the catalog's
// signature (AssetCatalogSignature) and its SHA-256 digests authenticate them as well.
constexpr HttpDownloader::Transport transport() { return HttpDownloader::Transport::ESP_HTTP; }
}  // namespace AssetDownloadService
