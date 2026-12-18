#pragma once

#include <cstddef>
#include <cstdint>

// Server certificate trust for the wolfSSL connections (beta.3 n° 2, TLS lot S1).
//
// The firmware already links ESP-IDF's root bundle (x509_crt_bundle, ~150 public roots, used
// by the OTA): for each root it keeps only the subject Name and the public key, not the
// certificate. wolfSSL needs root certificates, and parsing all 150 into every connection
// would cost tens of KB of heap (each parsed root keeps its own copy of its public key, 100 to
// 550 bytes, plus its hashes) and the parsing time of 150 certificates per connection. So the roots are given to
// wolfSSL lazily, as "trust anchors": a certificate rebuilt from the bundle's Name and key (CA, keyCertSign, no expiry,
// unsigned: wolfSSL never checks the signature of a root it is given).
//
// A connection starts with the anchors learned so far. When wolfSSL finds no signer,
// verifyCallback() does not accept: it only notes (in the MissingRoot passed with
// wolfSSL_SetCertCbCtx) which bundle root the server's chain names. The caller then calls
// learn() and, when it returns true, connects once more with a new context, which now holds
// that anchor. wolfSSL itself does the whole validation (signatures, dates, host name, key
// usage, path length, extended key usage, critical extensions): this code takes no trust
// decision, it only chooses which bundle root to hand over. Extra roots, for a server with a
// private certificate authority, are loaded into the context from the SD card by the caller.
//
// Bundle layout (ESP-IDF 5.4 and later): little-endian uint32 offsets, one per root (the
// first offset / 4 is the count), then per root a little-endian uint16 name length, a
// uint16 key length, the subject Name in DER and the SubjectPublicKeyInfo in DER.
struct WOLFSSL_CTX;
struct WOLFSSL_X509_STORE_CTX;

namespace tls_trust {

struct RootBundle {
  const uint8_t* data = nullptr;
  size_t size = 0;
};

// The root whose subject Name is exactly `name` (DER), and its SubjectPublicKeyInfo.
bool findRoot(const RootBundle& bundle, const uint8_t* name, size_t nameLength, const uint8_t** key, size_t* keyLength);

// The issuer and subject Names (DER), the authority key identifier (empty when the
// certificate has none), the signature algorithm OID (content bytes) of an X.509
// certificate (DER), and whether its ExtendedKeyUsage, when it has one, leaves out TLS
// server authentication (and anyExtendedKeyUsage). Pointers are into the certificate.
struct CertificateNames {
  const uint8_t* signatureAlgorithm = nullptr;
  size_t signatureAlgorithmLength = 0;
  const uint8_t* issuer = nullptr;
  size_t issuerLength = 0;
  const uint8_t* subject = nullptr;
  size_t subjectLength = 0;
  const uint8_t* authorityKeyId = nullptr;
  size_t authorityKeyIdLength = 0;
  const uint8_t* publicKey = nullptr;  // the SubjectPublicKeyInfo element, header included
  size_t publicKeyLength = 0;
  bool notForServers = false;
};
bool readCertificateNames(const uint8_t* certificate, size_t length, CertificateNames& out);

constexpr size_t kMaxKeyId = 32;

// Writes the trust anchor certificate (DER) for a root of the bundle: `name`, `key`
// (SubjectPublicKeyInfo, RSA or ECC), and, when `keyId` is not empty, a subject key
// identifier equal to it (wolfSSL finds a signer by the key identifier a certificate names
// as its authority's). Returns the anchor's length; nothing is written when `capacity` is
// smaller (call with capacity 0 to size the buffer). 0 for an unsupported key.
size_t buildAnchor(const uint8_t* name, size_t nameLength, const uint8_t* key, size_t keyLength, const uint8_t* keyId,
                   size_t keyIdLength, uint8_t* out, size_t capacity);

// A bundle root a server's chain needed: a hash of its Name and the key identifier the chain
// gave for it.
struct LearnedRoot {
  uint32_t nameHash = 0;
  uint8_t keyIdLength = 0;
  uint8_t keyId[kMaxKeyId] = {};
};
constexpr size_t kMaxLearned = 8;

// Filled by verifyCallback() for one connection: pass it with wolfSSL_SetCertCbCtx().
struct MissingRoot {
  bool found = false;
  LearnedRoot root;
};

// The bundle searched. Set once at startup, before the first connection; the data must stay
// valid for the life of the firmware (it is the bundle linked in flash).
void setBundle(const RootBundle& bundle);
const RootBundle& bundle();

// True for a signature algorithm accepted on a certificate the server sent: SHA-256 and
// above with RSA (PKCS #1 v1.5 or PSS) or ECDSA, and Ed25519. MD5 and SHA-1 are refused.
bool signatureAlgorithmAccepted(const uint8_t* oid, size_t length);

// Short labels for the logs: "P-256", "P-384", "P-521", "RSA-2048", "Ed25519" ("?" when
// unknown) for a SubjectPublicKeyInfo, "ecdsa-sha384", "rsa-sha256"... for a signature
// algorithm OID. Never longer than out's capacity (always NUL-terminated when capacity > 0).
void describePublicKey(const uint8_t* spki, size_t length, char* out, size_t capacity);
void describeSignatureAlgorithm(const uint8_t* oid, size_t length, char* out, size_t capacity);

// What the last chain verifyCallback() saw (the certificates the server sent, server's own
// first): each certificate's key and the algorithm its issuer signed it with. serial grows
// by one per completed chain (when the server's own certificate has been seen), so a caller
// can tell whether its request opened a new connection. Only for diagnostics: no trust
// decision reads it.
constexpr size_t kChainKeysShown = 3;
struct ChainKeys {
  uint32_t serial = 0;
  uint8_t certificates = 0;  // certificates the server sent
  char key[kChainKeysShown][10] = {};
  char signature[kChainKeysShown][14] = {};
};
ChainKeys lastChainKeys();
// "P-256 ecdsa-sha384 < P-384 ecdsa-sha384" (server's own first).
void formatChainKeys(const ChainKeys& chain, char* out, size_t capacity);

// wolfSSL verify callback, for wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_PEER, verifyCallback).
// wolfSSL must call it for every certificate (WOLFSSL_ALWAYS_VERIFY_CB and
// WOLFSSL_VERIFY_CB_ALL_CERTS). It never turns a
// failure into a success. It turns a success into a failure, for a certificate other than a
// self-issued one (a root the server also sends: the trust comes from the bundle), when the
// certificate is signed with an algorithm signatureAlgorithmAccepted() refuses (wolfSSL
// accepts SHA-1) or when its ExtendedKeyUsage excludes TLS servers (wolfSSL checks this only
// on the server's own certificate, not on intermediates). On a missing signer it fills the
// connection's MissingRoot, if the chain leads to a bundle root.
int verifyCallback(int preverify, WOLFSSL_X509_STORE_CTX* store);

// Adds the root to the anchors loaded into new contexts. True only when it was not known
// yet, so that a caller retries at most once per root (the oldest of kMaxLearned is dropped).
bool learn(const MissingRoot& missing);

// Loads into `ctx` the anchor of every learned root. Returns how many were loaded.
int loadLearnedAnchors(WOLFSSL_CTX* ctx);

// The learned roots, to keep them across deep sleep, and to restore them after a wake. A
// restored root whose Name is no longer in the bundle is simply never loaded.
size_t learnedRoots(LearnedRoot* out, size_t capacity);
void restoreLearnedRoots(const LearnedRoot* roots, size_t count);
void forgetLearnedRoots();

// The learned roots as kept in memory that survives deep sleep but not a power cut (RTC
// no-init memory, which holds anything after a cold start): a magic number and a CRC-32.
struct LearnedRootsRecord {
  uint32_t magic = 0;
  uint32_t count = 0;
  LearnedRoot roots[kMaxLearned];
  uint32_t crc = 0;
};
void saveLearnedRoots(LearnedRootsRecord& record);
// Restores the record's roots; on any doubt (magic, CRC, count, key identifier length) it
// forgets every root instead and returns false.
bool restoreLearnedRoots(const LearnedRootsRecord& record);

// Roots the user copied to the SD card for a private server: a private authority's root, or
// a self-signed server certificate, CA or not. Each file is PEM text (one certificate or
// several) or one DER certificate. addExtraRootFile() tries every certificate on its own in
// a scratch wolfSSL context and keeps only those wolfSSL accepts, so that a damaged one costs
// only itself; loadExtraRoots() then loads the kept ones, one by one, into each context as
// user-trusted roots (WOLFSSL_USER_CA: a self-signed certificate without the CA flag is
// its own anchor).
constexpr size_t kMaxExtraRootFileBytes = 16 * 1024;
constexpr size_t kMaxExtraRootBytes = 32 * 1024;
constexpr size_t kMaxExtraRoots = 32;
struct ExtraRootFile {
  int kept = 0;           // certificates accepted and kept
  int refused = 0;        // certificates (or a whole unreadable file) refused
  bool tooLarge = false;  // the file, or the room left, exceeds the limits: nothing kept
};
ExtraRootFile addExtraRootFile(const uint8_t* data, size_t length);
// The certificates kept, as loadExtraRoots() loads them into each context.
size_t extraRoots();
void forgetExtraRoots();
// Loads the kept certificates into `ctx`. Returns how many wolfSSL took.
int loadExtraRoots(WOLFSSL_CTX* ctx);

}  // namespace tls_trust
