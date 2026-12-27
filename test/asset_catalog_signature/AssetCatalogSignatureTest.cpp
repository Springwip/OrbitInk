#include <gtest/gtest.h>
#include <openssl/ec.h>
#include <openssl/evp.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "AssetCatalogSignature.h"

using AssetCatalogSignature::Envelope;

namespace {
// Signed with OpenSSL (openssl dgst -sha256 -sign, as scripts/export_pages_language_assets.py
// signs) by OrbitInk's release key, whose public half is the firmware's built-in
// ASSET_CATALOG_PUBLIC_KEY. The private key never leaves the maintainer's keychain.
const std::string RELEASE_ENVELOPE =
    "CrossInk signed asset catalog 1\n"
    "kind=hyphenation\n"
    "catalog=b028b1de2d88f6a1af0a32f69e1a5506227c3d6454cf36b53f33416970fcbeed\n"
    "notices=31605e4cf4944705e228beffae25b01f0dd49d3e25138ccf5c945ab67af95354\n"
    "sources=d7e8ae0ac7ddd7dc9b17ed8acac6d5c8e6e1c7e802c3520edc28cff590eacd7d\n"
    "signature=3046022100fef196c882b63d22eb5bfbfb4c97c08890d6a1fae464d1fdf801de9ede7cae42022100f9dba702023f14bcb2"
    "a5624d89ebc03aa5cd359f7cace18f8fd3cc80f96d35bf\n";

std::string hex(const uint8_t* bytes, size_t length) {
  std::string out;
  char pair[3];
  for (size_t i = 0; i < length; ++i) {
    std::snprintf(pair, sizeof(pair), "%02x", bytes[i]);
    out += pair;
  }
  return out;
}

std::string signedLines(const char* kind = "hyphenation") {
  return std::string("CrossInk signed asset catalog 1\nkind=") + kind + "\ncatalog=" + std::string(64, 'a') +
         "\nnotices=" + std::string(64, 'b') + "\nsources=" + std::string(64, 'c') + "\n";
}

struct TestKey {
  EVP_PKEY* key = EVP_EC_gen("P-256");
  uint8_t publicKey[AssetCatalogSignature::PUBLIC_KEY_BYTES] = {};

  TestKey() {
    size_t length = 0;
    EXPECT_EQ(EVP_PKEY_get_octet_string_param(key, "pub", publicKey, sizeof(publicKey), &length), 1);
    EXPECT_EQ(length, sizeof(publicKey));
  }
  ~TestKey() { EVP_PKEY_free(key); }
  std::string sign(const std::string& lines) {
    uint8_t der[80];
    size_t length = sizeof(der);
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    EXPECT_EQ(EVP_DigestSignInit(context, nullptr, EVP_sha256(), nullptr, key), 1);
    EXPECT_EQ(EVP_DigestSign(context, der, &length, reinterpret_cast<const uint8_t*>(lines.data()), lines.size()), 1);
    EVP_MD_CTX_free(context);
    return lines + "signature=" + hex(der, length) + "\n";
  }
  const char* verify(const std::string& text, Envelope& out) const {
    return AssetCatalogSignature::verifyWithKey(text.data(), text.size(), publicKey, out);
  }
};

const char* verifyBuiltIn(const std::string& text, Envelope& out) {
  return AssetCatalogSignature::verify(text.data(), text.size(), out);
}
}  // namespace

TEST(AssetCatalogSignature, AcceptsTheReleaseKeysOpenSslSignature) {
  Envelope out;
  EXPECT_EQ(verifyBuiltIn(RELEASE_ENVELOPE, out), nullptr);
  EXPECT_STREQ(out.catalog, "b028b1de2d88f6a1af0a32f69e1a5506227c3d6454cf36b53f33416970fcbeed");
  EXPECT_STREQ(out.notices, "31605e4cf4944705e228beffae25b01f0dd49d3e25138ccf5c945ab67af95354");
  EXPECT_STREQ(out.sources, "d7e8ae0ac7ddd7dc9b17ed8acac6d5c8e6e1c7e802c3520edc28cff590eacd7d");
}

TEST(AssetCatalogSignature, RefusesATranslationEnvelope) {
  TestKey signer;
  Envelope out;
  EXPECT_STREQ(signer.verify(signer.sign(signedLines("translation")), out), "envelope kind");
}

TEST(AssetCatalogSignature, RefusesAnyChangeToTheSignedLines) {
  for (const char* field : {"catalog=", "notices=", "sources="}) {
    std::string text = RELEASE_ENVELOPE;
    const size_t at = text.find(field) + std::strlen(field);
    text[at] = text[at] == '0' ? '1' : '0';
    Envelope out;
    EXPECT_STREQ(verifyBuiltIn(text, out), "signature does not match the catalog key") << field;
    EXPECT_STREQ(out.catalog, "") << "a refused envelope vouches for nothing";
  }
}

TEST(AssetCatalogSignature, AcceptsItsOwnKeyOnly) {
  TestKey signer;
  TestKey other;
  const std::string text = signer.sign(signedLines());
  Envelope out;
  EXPECT_EQ(signer.verify(text, out), nullptr);
  EXPECT_STREQ(out.sources, std::string(64, 'c').c_str());
  EXPECT_STREQ(other.verify(text, out), "signature does not match the catalog key");
  EXPECT_NE(verifyBuiltIn(text, out), nullptr);
}

TEST(AssetCatalogSignature, RefusesMalformedEnvelopes) {
  TestKey signer;
  const std::string good = signer.sign(signedLines());
  std::string upper = signedLines();
  upper[upper.find("catalog=") + 8] = 'A';
  std::string crlf = signedLines();
  crlf.insert(crlf.find("\nkind="), "\r");
  const std::string cases[] = {
      "",
      good.substr(0, good.size() - 1),                                       // no final newline
      good + "x",                                                            // trailing data
      signer.sign(upper),                                                    // digests are lowercase hex
      signer.sign(crlf),                                                     // header line must be exact
      signer.sign(signedLines().substr(0, signedLines().find("notices="))),  // missing fields
      good.substr(0, good.find("signature=")) + "signature=30\n",            // too short to be DER
      good + std::string(AssetCatalogSignature::MAX_ENVELOPE_BYTES, '\n'),   // oversize
  };
  for (const auto& text : cases) {
    Envelope out;
    EXPECT_NE(signer.verify(text, out), nullptr) << text;
  }
}

#ifdef SIMULATOR
TEST(AssetCatalogSignature, SimulatorAlsoTrustsTheSmokeTestKey) {
  TestKey smoke;
  const std::string text = smoke.sign(signedLines("hyphenation"));
  Envelope out;
  unsetenv("ORBITINK_SIM_ASSET_CATALOG_KEY");
  EXPECT_NE(verifyBuiltIn(text, out), nullptr);
  setenv("ORBITINK_SIM_ASSET_CATALOG_KEY", hex(smoke.publicKey, sizeof(smoke.publicKey)).c_str(), 1);
  EXPECT_EQ(verifyBuiltIn(text, out), nullptr);
  EXPECT_EQ(verifyBuiltIn(RELEASE_ENVELOPE, out), nullptr) << "the release key still holds";
  unsetenv("ORBITINK_SIM_ASSET_CATALOG_KEY");
}
#endif
