#include "CopyProtection.h"

#include <Logging.h>
#include <ZipFile.h>

#include "Epub/parsers/EncryptionManifestProbe.h"

namespace copyprotection {

bool refuses(const std::string& epubPath) {
  static constexpr const char* MANIFEST = "META-INF/encryption.xml";
  size_t manifestSize = 0;
  if (!ZipFile(epubPath).getInflatedFileSize(MANIFEST, &manifestSize)) return false;
  EncryptionManifestProbe manifest;
  if (!manifest.setup() || !ZipFile(epubPath).readFileToStream(MANIFEST, manifest, 512) || !manifest.finish()) {
    LOG_ERR("EBP", "Cannot read encryption manifest");
    return true;
  }
  if (!manifest.hasEncryptedContent()) return false;
  LOG_ERR("EBP", "Copy-protected book");
  return true;
}

}  // namespace copyprotection
