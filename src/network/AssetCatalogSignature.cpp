#include "AssetCatalogSignature.h"

#include <mbedtls/sha256.h>
#ifdef SIMULATOR
#include <openssl/evp.h>
#include <openssl/x509.h>
#else
#include <mbedtls/pk.h>
#include <psa/crypto.h>
#endif

#include <cstdlib>
#include <cstring>

// The public half of the key the release workflows sign with (secret
// ASSET_CATALOG_SIGNING_KEY). A build for another asset host passes its own through
// ORBITINK_ASSET_CATALOG_KEY (scripts/git_branch.py).
#ifndef ASSET_CATALOG_PUBLIC_KEY
#define ASSET_CATALOG_PUBLIC_KEY                                                                     \
  "0414ad59ee78bad3ce82d11fa0b5b4b10abd6d1079a4913f61b0d716a2b914f2bdb4a992cdacbb86d399dbb469be833e" \
  "28f7431a5a5146bf554402a6be78ac7722"
#endif

namespace AssetCatalogSignature {
namespace {
constexpr char HEADER[] = "CrossInk signed asset catalog 1\n";
constexpr size_t MAX_DER_BYTES = 72;  // ECDSA P-256: SEQUENCE of two INTEGERs of up to 33 bytes

int hexValue(const char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;  // lowercase only, as the producer writes it
}

bool decodeHex(const char* hex, const size_t hexLength, uint8_t* out, const size_t capacity) {
  if (hexLength % 2 || hexLength / 2 > capacity) return false;
  for (size_t i = 0; i < hexLength; i += 2) {
    const int high = hexValue(hex[i]);
    const int low = hexValue(hex[i + 1]);
    if (high < 0 || low < 0) return false;
    out[i / 2] = static_cast<uint8_t>(high << 4 | low);
  }
  return true;
}

// Reads one "name=value\n" line at cursor and advances past it.
bool readField(const char*& cursor, const char* end, const char* name, const char*& value, size_t& valueLength) {
  const size_t nameLength = std::strlen(name);
  if (static_cast<size_t>(end - cursor) <= nameLength || std::memcmp(cursor, name, nameLength) != 0 ||
      cursor[nameLength] != '=')
    return false;
  value = cursor + nameLength + 1;
  const auto* newline = static_cast<const char*>(std::memchr(value, '\n', static_cast<size_t>(end - value)));
  if (!newline) return false;
  valueLength = static_cast<size_t>(newline - value);
  cursor = newline + 1;
  return true;
}

bool readDigest(const char*& cursor, const char* end, const char* name, char (&out)[65]) {
  const char* value = nullptr;
  size_t length = 0;
  uint8_t ignored[32];
  if (!readField(cursor, end, name, value, length) || length != 64 || !decodeHex(value, length, ignored, 32))
    return false;
  std::memcpy(out, value, 64);
  out[64] = '\0';
  return true;
}

bool signatureHolds(const uint8_t* der, const size_t derLength, const uint8_t (&digest)[32],
                    const uint8_t (&publicKey)[PUBLIC_KEY_BYTES]) {
  // SubjectPublicKeyInfo of an uncompressed P-256 point: this header, then the point.
  static constexpr uint8_t P256_HEADER[] = {0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2A, 0x86, 0x48,
                                            0xCE, 0x3D, 0x02, 0x01, 0x06, 0x08, 0x2A, 0x86, 0x48,
                                            0xCE, 0x3D, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00};
  uint8_t spki[sizeof(P256_HEADER) + PUBLIC_KEY_BYTES];
  std::memcpy(spki, P256_HEADER, sizeof(P256_HEADER));
  std::memcpy(spki + sizeof(P256_HEADER), publicKey, PUBLIC_KEY_BYTES);
#ifdef SIMULATOR
  const uint8_t* at = spki;
  EVP_PKEY* key = d2i_PUBKEY(nullptr, &at, sizeof(spki));
  EVP_PKEY_CTX* context = key ? EVP_PKEY_CTX_new(key, nullptr) : nullptr;
  const bool ok = context && EVP_PKEY_verify_init(context) == 1 &&
                  EVP_PKEY_verify(context, der, derLength, digest, sizeof(digest)) == 1;
  EVP_PKEY_CTX_free(context);
  EVP_PKEY_free(key);
#else
  if (psa_crypto_init() != PSA_SUCCESS) return false;
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  const bool ok = mbedtls_pk_parse_public_key(&key, spki, sizeof(spki)) == 0 &&
                  mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), der, derLength) == 0;
  mbedtls_pk_free(&key);
#endif
  return ok;
}

bool parseKey(const char* hex, uint8_t (&out)[PUBLIC_KEY_BYTES]) {
  return hex && std::strlen(hex) == 2 * PUBLIC_KEY_BYTES &&
         decodeHex(hex, 2 * PUBLIC_KEY_BYTES, out, PUBLIC_KEY_BYTES) && out[0] == 0x04;
}
}  // namespace

bool decodeDigest(const char (&hex)[65], uint8_t (&out)[32]) {
  return std::strlen(hex) == 64 && decodeHex(hex, 64, out, sizeof(out));
}

const char* verifyWithKey(const char* text, const size_t length, const uint8_t (&publicKey)[PUBLIC_KEY_BYTES],
                          Envelope& out) {
  out = {};
  if (!text || length > MAX_ENVELOPE_BYTES) return "envelope size";
  const char* cursor = text;
  const char* end = text + length;
  constexpr size_t headerLength = sizeof(HEADER) - 1;
  if (length < headerLength || std::memcmp(cursor, HEADER, headerLength) != 0) return "envelope header";
  cursor += headerLength;

  const char* value = nullptr;
  size_t valueLength = 0;
  constexpr char kindName[] = "hyphenation";
  if (!readField(cursor, end, "kind", value, valueLength) || valueLength != std::strlen(kindName) ||
      std::memcmp(value, kindName, valueLength) != 0)
    return "envelope kind";
  if (!readDigest(cursor, end, "catalog", out.catalog) || !readDigest(cursor, end, "notices", out.notices) ||
      !readDigest(cursor, end, "sources", out.sources))
    return "envelope digest";

  const size_t signedLength = static_cast<size_t>(cursor - text);
  uint8_t der[MAX_DER_BYTES];
  if (!readField(cursor, end, "signature", value, valueLength) || cursor != end || valueLength < 16 ||
      !decodeHex(value, valueLength, der, sizeof(der)))
    return "envelope signature";
  uint8_t digest[32];
  if (mbedtls_sha256(reinterpret_cast<const uint8_t*>(text), signedLength, digest, /*is224=*/0) != 0)
    return "envelope hash";
  if (!signatureHolds(der, valueLength / 2, digest, publicKey)) {
    out = {};
    return "signature does not match the catalog key";
  }
  return nullptr;
}

const char* verify(const char* text, const size_t length, Envelope& out) {
  uint8_t key[PUBLIC_KEY_BYTES];
  if (!parseKey(ASSET_CATALOG_PUBLIC_KEY, key)) return "invalid built-in catalog key";
  const char* error = verifyWithKey(text, length, key, out);
#ifdef SIMULATOR
  if (error && parseKey(std::getenv("ORBITINK_SIM_ASSET_CATALOG_KEY"), key))
    error = verifyWithKey(text, length, key, out);
#endif
  return error;
}
}  // namespace AssetCatalogSignature
