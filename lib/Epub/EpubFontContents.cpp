#include <FsHelpers.h>
#include <Logging.h>

#include <cstring>

#include "Epub.h"
#include "Epub/parsers/AdobeFontObfuscation.h"

bool Epub::readFontContentsToStream(const std::string& itemHref, Print& out, size_t chunkSize) const {
  const std::string path = FsHelpers::normalisePath(itemHref);
  bool adobe = false;
  {
    size_t size = 0;
    if (!getItemSize("META-INF/encryption.xml", &size)) return readItemContentsToStream(path, out, chunkSize);
    AdobeFontObfuscation manifest(&path);
    if (!manifest.setup() || !readItemContentsToStream("META-INF/encryption.xml", manifest, 512) ||
        !manifest.finish()) {
      LOG_ERR("EBP", "Cannot read font obfuscation manifest");
      return false;
    }
    if (!manifest.isAdobeFont() && !manifest.isIdpfFont()) return readItemContentsToStream(path, out, chunkSize);
    adobe = manifest.isAdobeFont();
  }

  uint8_t key[20]{};
  size_t keyLength = 0;
  {
    // Read independently of the metadata cache so previously opened books also
    // work, without adding persistent identifier state or changing the cache format.
    // The parser (about 400 bytes of stack with its two SHA-1 states) and its expat
    // heap are released before the font is streamed.
    std::string opfPath;
    if (!findContentOpfFile(&opfPath)) return false;
    AdobeFontObfuscation package;
    if (!package.setup() || !readItemContentsToStream(opfPath, package, 512) || !package.finish()) {
      LOG_ERR("EBP", "Cannot read package identifiers for an obfuscated font: %s", path.c_str());
      return false;
    }
    if (adobe) {
      if (!package.hasKey()) {
        LOG_ERR("EBP", "Cannot find UUID for Adobe-obfuscated font: %s", path.c_str());
        return false;
      }
      keyLength = package.key().size();
      memcpy(key, package.key().data(), keyLength);
    } else {
      // IDPF (EPUB 3 font embedding): the key is the SHA-1 of the unique identifier.
      if (!package.hasIdpfKey()) {
        LOG_ERR("EBP", "Cannot find the unique identifier for IDPF-obfuscated font: %s", path.c_str());
        return false;
      }
      const Sha1::Digest digest = package.idpfKey();
      keyLength = digest.size();
      memcpy(key, digest.data(), keyLength);
    }
  }
  ObfuscatedFontStream font(out, key, keyLength, adobe ? 1024 : 1040);
  return readItemContentsToStream(path, font, chunkSize);
}
