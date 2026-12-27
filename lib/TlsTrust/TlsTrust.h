#pragma once

#include <cstddef>
#include <cstdint>

// Which servers the https connections trust (freeink::SecureClient, over Mbed TLS).
//
// Mbed TLS does the whole validation: signatures, dates, host name, key usage, path length,
// critical extensions, SHA-256 at least. This code only tells it, one certificate at a time
// (trustedCa()), which trusted roots may have issued that certificate:
//  - the public roots of ESP-IDF's bundle, already in flash (~150). For each root it keeps the
//    subject Name and the public key, not the certificate, so a root is handed over as a
//    certificate rebuilt from both (its signature is never checked, a root is trusted as is);
//  - the roots of private servers the user copied to the SD card.
// Nothing is loaded for a connection beyond the root its chain names.
//
// Bundle layout (ESP-IDF 5.4 and later): little-endian uint32 offsets, one per root (the
// first offset / 4 is the count), then per root a little-endian uint16 name length, a
// uint16 key length, the subject Name in DER and the SubjectPublicKeyInfo in DER.
struct mbedtls_x509_crt;

namespace tls_trust {

struct RootBundle {
  const uint8_t* data = nullptr;
  size_t size = 0;
};

// The bundle searched. Set once at startup, before the first connection; the data must stay
// valid for the life of the firmware (it is the bundle linked in flash).
void setBundle(const RootBundle& bundle);

// The root whose subject Name is exactly `name` (DER), and its SubjectPublicKeyInfo.
bool findRoot(const RootBundle& bundle, const uint8_t* name, size_t nameLength, const uint8_t** key, size_t* keyLength);

// mbedtls_ssl_conf_ca_cb() callback: the trusted roots whose Name is `child`'s issuer, in a
// list Mbed TLS frees. An empty list is not an error: the chain is then refused, or goes on
// with a certificate the server sent.
int trustedCa(void*, const mbedtls_x509_crt* child, mbedtls_x509_crt** candidates);

// mbedtls_ssl_conf_verify() callback, called from the root down to the server's certificate.
// It refuses an intermediate whose ExtendedKeyUsage excludes TLS servers (Mbed TLS checks only
// the server's own). For a certificate of the SD card it drops what does not apply to a trust
// anchor: its own dates, and "not trusted" for a self-signed server certificate that is not
// marked as a CA. The server's own dates and host name always apply.
int verifyCertificate(void*, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);

// The keys of the last verified chain, the server's certificate first, without its root:
// "P-256 ecdsa-sha384 < P-384 ecdsa-sha384". serial grows by one per chain, so a caller can
// tell whether its request opened a new connection. Only for the logs.
constexpr size_t kChainKeysShown = 3;
struct ChainKeys {
  uint32_t serial = 0;
  uint8_t certificates = 0;
  char key[kChainKeysShown][10] = {};
  char signature[kChainKeysShown][14] = {};
};
ChainKeys lastChainKeys();
void formatChainKeys(const ChainKeys& chain, char* out, size_t capacity);

// Roots the user copied to the SD card for a private server: a private authority's root, or
// a self-signed server certificate, CA or not. Each file is PEM text (one certificate or
// several) or one DER certificate; a damaged certificate costs only itself.
constexpr size_t kMaxExtraRootFileBytes = 16 * 1024;
constexpr size_t kMaxExtraRootBytes = 32 * 1024;
constexpr size_t kMaxExtraRoots = 32;
struct ExtraRootFile {
  int kept = 0;           // certificates accepted and kept
  int refused = 0;        // certificates (or a whole unreadable file) refused
  bool tooLarge = false;  // the file, or the room left, exceeds the limits: nothing kept
};
ExtraRootFile addExtraRootFile(const uint8_t* data, size_t length);
size_t extraRoots();
void forgetExtraRoots();

}  // namespace tls_trust
