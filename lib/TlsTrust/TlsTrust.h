#pragma once

#include <cstddef>
#include <cstdint>

// Server certificate trust for the wolfSSL connections (beta.3 n° 2, TLS lot S1).
//
// wolfSSL is given no root certificates. When it reaches the top of the chain a server sent
// and finds no signer, its verify callback asks verifyCallback() below, which looks the
// certificate's issuer up in ESP-IDF's root bundle (the x509_crt_bundle already linked for
// the OTA, ~150 public roots) and checks the signature with that root's public key, as
// esp_crt_bundle does for mbedTLS. Every other verification error (wrong host name,
// expired certificate, bad signature) is refused. Extra roots, for a server with a private
// certificate authority, are loaded into the context from the SD card by the caller.
//
// Bundle layout (ESP-IDF 5.4 and later): little-endian uint32 offsets, one per root (the
// first offset / 4 is the count), then per root a little-endian uint16 name length, a
// uint16 key length, the subject Name in DER and the SubjectPublicKeyInfo in DER.
struct WOLFSSL_X509_STORE_CTX;

namespace tls_trust {

struct RootBundle {
  const uint8_t* data = nullptr;
  size_t size = 0;
};

// The fields of an X.509 certificate (DER) that trust decisions need. Pointers are into the
// certificate. Times are YYYYMMDDHHMMSS in UTC.
struct CertificateFields {
  const uint8_t* issuer = nullptr;
  size_t issuerLength = 0;
  const uint8_t* subject = nullptr;
  size_t subjectLength = 0;
  const uint8_t* publicKey = nullptr;  // SubjectPublicKeyInfo
  size_t publicKeyLength = 0;
  uint64_t notBefore = 0;
  uint64_t notAfter = 0;
  bool isCa = false;  // BasicConstraints cA
};
bool readCertificate(const uint8_t* certificate, size_t length, CertificateFields& out);

struct ChainCertificate {
  const uint8_t* data = nullptr;
  size_t length = 0;
};
constexpr size_t kMaxChain = 8;
constexpr size_t kMaxIntermediates = 4;

// True when chain[start] leads to a bundle root: every certificate on the path is valid at
// `now` (YYYYMMDDHHMMSS; 0, an unknown clock, refuses), and each is signed either by a bundle
// root or by another certificate of the chain that is a CA, and so on.
bool chainEndsAtBundleRoot(const RootBundle& bundle, const ChainCertificate* chain, size_t count, size_t start,
                           uint64_t now);

// The root whose subject Name is exactly `name` (DER), and its SubjectPublicKeyInfo.
bool findRoot(const RootBundle& bundle, const uint8_t* name, size_t nameLength, const uint8_t** key, size_t* keyLength);

// The issuer Name (DER) inside an X.509 certificate (DER).
bool certificateIssuer(const uint8_t* certificate, size_t length, const uint8_t** name, size_t* nameLength);

// True when `certificate` (DER) is signed by the key of the bundle root named as its issuer.
bool signedByBundleRoot(const RootBundle& bundle, const uint8_t* certificate, size_t length);

// The bundle verifyCallback() searches. Set once at startup; the data must stay valid.
void setBundle(const RootBundle& bundle);
const RootBundle& bundle();

// wolfSSL verify callback, for wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_PEER, verifyCallback).
// Accepts only a certificate wolfSSL found no signer for and that a bundle root signed.
int verifyCallback(int preverify, WOLFSSL_X509_STORE_CTX* store);

}  // namespace tls_trust
