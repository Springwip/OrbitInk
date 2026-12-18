#include "TlsTrust.h"

#include <Memory.h>
#include <wolfssl/ssl.h>
#include <wolfssl/wolfcrypt/asn.h>
#include <wolfssl/wolfcrypt/error-crypt.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <string>
#include <string_view>

// Without them wolfSSL calls verifyCallback() only on errors (or, without the second one, on
// the server's own certificate but not on intermediates), and the checks it adds are lost.
#if !defined(WOLFSSL_ALWAYS_VERIFY_CB) || !defined(WOLFSSL_VERIFY_CB_ALL_CERTS)
#if !defined(OPENSSL_EXTRA)  // OpenSSL-compatible builds call it for every certificate
#error "TlsTrust needs wolfSSL built with WOLFSSL_ALWAYS_VERIFY_CB and WOLFSSL_VERIFY_CB_ALL_CERTS"
#endif
#endif

namespace tls_trust {
namespace {

RootBundle s_bundle;
std::mutex s_chainMutex;
ChainKeys s_chain;
ChainKeys s_chainPending;
std::mutex s_learnedMutex;
LearnedRoot s_learned[kMaxLearned];
size_t s_learnedCount = 0;
size_t s_nextSlot = 0;

uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

uint16_t readU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

uint32_t nameHash(const uint8_t* name, const size_t length) {
  uint32_t hash = 2166136261u;  // FNV-1a
  for (size_t i = 0; i < length; ++i) hash = (hash ^ name[i]) * 16777619u;
  return hash;
}

// Calls visit(name, nameLength, key, keyLength) for each root until it returns true. False,
// without any visit, when one entry of the bundle is out of bounds; false when no visit
// returned true.
template <typename Visit>
bool forEachRoot(const RootBundle& bundle, Visit visit) {
  if (bundle.data == nullptr || bundle.size < 4) return false;
  const uint32_t tableSize = readU32(bundle.data);
  if (tableSize == 0 || tableSize % 4 != 0 || tableSize > bundle.size) return false;
  for (const bool visiting : {false, true}) {
    for (uint32_t i = 0; i < tableSize / 4; ++i) {
      const uint32_t at = readU32(bundle.data + 4 * i);
      if (at < tableSize || static_cast<size_t>(at) + 4 > bundle.size) return false;
      const uint16_t nameLength = readU16(bundle.data + at);
      const uint16_t keyLength = readU16(bundle.data + at + 2);
      if (static_cast<size_t>(at) + 4 + nameLength + keyLength > bundle.size) return false;
      const uint8_t* name = bundle.data + at + 4;
      if (visiting && visit(name, static_cast<size_t>(nameLength), name + nameLength, static_cast<size_t>(keyLength)))
        return true;
    }
  }
  return false;
}

// One DER element at `at`: its tag, where its content starts and how long it is.
struct Element {
  uint8_t tag = 0;
  size_t header = 0;
  size_t length = 0;
  size_t total() const { return header + length; }
};

bool readElement(const uint8_t* data, const size_t size, const size_t at, Element& out) {
  if (at + 2 > size) return false;
  out.tag = data[at];
  const uint8_t first = data[at + 1];
  if (first < 0x80) {
    out.header = 2;
    out.length = first;
  } else {
    const size_t bytes = first & 0x7F;
    if (bytes == 0 || bytes > 3 || at + 2 + bytes > size) return false;
    size_t length = 0;
    for (size_t i = 0; i < bytes; ++i) length = length << 8 | data[at + 2 + i];
    out.header = 2 + bytes;
    out.length = length;
  }
  return at + out.total() <= size;
}

constexpr uint8_t SEQUENCE = 0x30;
constexpr uint8_t OID_TAG = 0x06;
constexpr uint8_t OCTET_STRING = 0x04;
constexpr uint8_t RSA_ENCRYPTION[] = {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01};
constexpr uint8_t EC_PUBLIC_KEY[] = {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01};
constexpr uint8_t AUTHORITY_KEY_ID[] = {0x55, 0x1D, 0x23};

// Whether an ExtendedKeyUsage value (SEQUENCE OF OID) allows TLS server authentication.
bool usageAllowsServer(const uint8_t* value, const size_t size) {
  static constexpr uint8_t SERVER_AUTH[] = {0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01};
  static constexpr uint8_t ANY_USAGE[] = {0x55, 0x1D, 0x25, 0x00};
  Element list, oid;
  if (!readElement(value, size, 0, list) || list.tag != SEQUENCE) return false;
  for (size_t at = list.header; at < list.total(); at += oid.total()) {
    if (!readElement(value, list.total(), at, oid) || oid.tag != OID_TAG) return false;
    const uint8_t* bytes = value + at + oid.header;
    if ((oid.length == sizeof(SERVER_AUTH) && memcmp(bytes, SERVER_AUTH, sizeof(SERVER_AUTH)) == 0) ||
        (oid.length == sizeof(ANY_USAGE) && memcmp(bytes, ANY_USAGE, sizeof(ANY_USAGE)) == 0))
      return true;
  }
  return false;
}

// From the content of the [3] extensions wrapper: the authority key identifier ([0]
// keyIdentifier of AuthorityKeyIdentifier, left empty when there is none) and whether an
// ExtendedKeyUsage extension restricts the certificate away from TLS servers.
bool readExtensions(const uint8_t* data, const size_t size, CertificateNames& out) {
  static constexpr uint8_t EXTENDED_KEY_USAGE[] = {0x55, 0x1D, 0x25};
  Element list, extension, part;
  if (!readElement(data, size, 0, list) || list.tag != SEQUENCE) return false;
  for (size_t at = list.header; at < list.total(); at += extension.total()) {
    if (!readElement(data, size, at, extension) || extension.tag != SEQUENCE) return false;
    const size_t end = at + extension.total();
    size_t inner = at + extension.header;
    if (!readElement(data, end, inner, part) || part.tag != OID_TAG) return false;
    const uint8_t* oid = data + inner + part.header;
    const bool isAuthorityKeyId =
        part.length == sizeof(AUTHORITY_KEY_ID) && memcmp(oid, AUTHORITY_KEY_ID, sizeof(AUTHORITY_KEY_ID)) == 0;
    const bool isExtendedKeyUsage =
        part.length == sizeof(EXTENDED_KEY_USAGE) && memcmp(oid, EXTENDED_KEY_USAGE, sizeof(EXTENDED_KEY_USAGE)) == 0;
    inner += part.total();
    if (!readElement(data, end, inner, part)) return false;
    if (part.tag == 0x01) {  // critical
      inner += part.total();
      if (!readElement(data, end, inner, part)) return false;
    }
    if (!isAuthorityKeyId && !isExtendedKeyUsage) continue;
    if (part.tag != OCTET_STRING) return false;
    const uint8_t* value = data + inner + part.header;
    if (isExtendedKeyUsage) {
      out.notForServers = !usageAllowsServer(value, part.length);
      continue;
    }
    Element identifier, keyId;
    if (!readElement(value, part.length, 0, identifier) || identifier.tag != SEQUENCE) return false;
    if (identifier.length == 0) continue;
    if (!readElement(value, part.length, identifier.header, keyId)) return false;
    if (keyId.tag != 0x80) continue;  // only the issuer name and serial number
    out.authorityKeyId = value + identifier.header + keyId.header;
    out.authorityKeyIdLength = keyId.length;
  }
  return true;
}

// Appends DER to a caller's buffer, or only counts when it does not fit.
struct Writer {
  uint8_t* out;
  size_t capacity;
  size_t at = 0;
  void bytes(const uint8_t* data, const size_t length) {
    if (out != nullptr && at + length <= capacity) memcpy(out + at, data, length);
    at += length;
  }
  void header(const uint8_t tag, const size_t length) {
    uint8_t h[4] = {tag};
    size_t n = 2;
    if (length < 0x80) {
      h[1] = static_cast<uint8_t>(length);
    } else if (length < 0x100) {
      h[1] = 0x81;
      h[2] = static_cast<uint8_t>(length);
      n = 3;
    } else {
      h[1] = 0x82;
      h[2] = static_cast<uint8_t>(length >> 8);
      h[3] = static_cast<uint8_t>(length);
      n = 4;
    }
    bytes(h, n);
  }
};

size_t headerLength(const size_t length) { return length < 0x80 ? 2 : length < 0x100 ? 3 : 4; }

// Which signature algorithm the anchor names (any value wolfSSL parses for that key type:
// the anchor's own signature is never checked).
bool algorithmFor(const uint8_t* spki, const size_t size, const uint8_t** algorithm, size_t* algorithmLength) {
  static constexpr uint8_t SHA256_WITH_RSA[] = {0x30, 0x0D, 0x06, 0x09, 0x2A, 0x86, 0x48, 0x86,
                                                0xF7, 0x0D, 0x01, 0x01, 0x0B, 0x05, 0x00};
  static constexpr uint8_t ECDSA_WITH_SHA256[] = {0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86,
                                                  0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02};
  Element outer, algorithmId, oid;
  if (!readElement(spki, size, 0, outer) || outer.tag != SEQUENCE || outer.total() != size) return false;
  if (!readElement(spki, size, outer.header, algorithmId) || algorithmId.tag != SEQUENCE) return false;
  const size_t oidAt = outer.header + algorithmId.header;
  if (!readElement(spki, size, oidAt, oid) || oid.tag != OID_TAG) return false;
  const uint8_t* oidBytes = spki + oidAt + oid.header;
  if (oid.length == sizeof(RSA_ENCRYPTION) && memcmp(oidBytes, RSA_ENCRYPTION, sizeof(RSA_ENCRYPTION)) == 0) {
    *algorithm = SHA256_WITH_RSA;
    *algorithmLength = sizeof(SHA256_WITH_RSA);
    return true;
  }
  if (oid.length == sizeof(EC_PUBLIC_KEY) && memcmp(oidBytes, EC_PUBLIC_KEY, sizeof(EC_PUBLIC_KEY)) == 0) {
    *algorithm = ECDSA_WITH_SHA256;
    *algorithmLength = sizeof(ECDSA_WITH_SHA256);
    return true;
  }
  return false;
}

bool sameRoot(const LearnedRoot& a, const LearnedRoot& b) {
  return a.nameHash == b.nameHash && a.keyIdLength == b.keyIdLength && memcmp(a.keyId, b.keyId, a.keyIdLength) == 0;
}

bool noSignerError(const int error) {
#ifdef OPENSSL_COMPATIBLE_DEFAULTS
  // Such builds (the system library of the host tests) report the OpenSSL code.
  if (error == WOLFSSL_X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY) return true;
#endif
  return error == ASN_NO_SIGNER_E;
}

}  // namespace

bool findRoot(const RootBundle& bundle, const uint8_t* name, const size_t nameLength, const uint8_t** key,
              size_t* keyLength) {
  if (name == nullptr) return false;
  return forEachRoot(bundle, [&](const uint8_t* entryName, const size_t entryNameLength, const uint8_t* entryKey,
                                 const size_t entryKeyLength) {
    if (entryNameLength != nameLength || memcmp(entryName, name, nameLength) != 0) return false;
    *key = entryKey;
    *keyLength = entryKeyLength;
    return true;
  });
}

bool readCertificateNames(const uint8_t* certificate, const size_t length, CertificateNames& out) {
  // Certificate ::= SEQUENCE { tbsCertificate SEQUENCE { [0] version OPTIONAL, serialNumber,
  //   signature AlgorithmIdentifier, issuer Name, validity, subject Name, subjectPublicKeyInfo,
  //   [1] [2] OPTIONAL, [3] extensions OPTIONAL } ... }
  out = CertificateNames{};
  Element outer, tbs, field;
  if (certificate == nullptr || !readElement(certificate, length, 0, outer) || outer.tag != SEQUENCE ||
      outer.total() != length)
    return false;
  size_t at = outer.header;
  if (!readElement(certificate, length, at, tbs) || tbs.tag != SEQUENCE) return false;
  const size_t tbsEnd = at + tbs.total();
  Element algorithm, oid;  // signatureAlgorithm, after tbsCertificate
  if (!readElement(certificate, length, tbsEnd, algorithm) || algorithm.tag != SEQUENCE ||
      !readElement(certificate, tbsEnd + algorithm.total(), tbsEnd + algorithm.header, oid) || oid.tag != OID_TAG)
    return false;
  out.signatureAlgorithm = certificate + tbsEnd + algorithm.header + oid.header;
  out.signatureAlgorithmLength = oid.length;
  at += tbs.header;
  if (!readElement(certificate, tbsEnd, at, field)) return false;
  if (field.tag == 0xA0) {  // version
    at += field.total();
    if (!readElement(certificate, tbsEnd, at, field)) return false;
  }
  if (field.tag != 0x02) return false;  // serialNumber
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // signature
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // issuer
  out.issuer = certificate + at;
  out.issuerLength = field.total();
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // validity
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // subject
  out.subject = certificate + at;
  out.subjectLength = field.total();
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // subjectPublicKeyInfo
  out.publicKey = certificate + at;
  out.publicKeyLength = field.total();
  at += field.total();
  while (at < tbsEnd) {
    if (!readElement(certificate, tbsEnd, at, field)) return false;
    if (field.tag == 0xA3 && !readExtensions(certificate + at + field.header, field.length, out)) return false;
    at += field.total();
  }
  return true;
}

size_t buildAnchor(const uint8_t* name, const size_t nameLength, const uint8_t* key, const size_t keyLength,
                   const uint8_t* keyId, const size_t keyIdLength, uint8_t* out, const size_t capacity) {
  static constexpr uint8_t VERSION_3_SERIAL_1[] = {0xA0, 0x03, 0x02, 0x01, 0x02, 0x02, 0x01, 0x01};
  // 2000-01-01 to 9999-12-31: bundle roots carry no dates (esp_crt_bundle ignores them too).
  static constexpr uint8_t VALIDITY[] = {0x30, 0x20, 0x17, 0x0D, '0', '0',  '0',  '1', '0', '1', '0', '0',
                                         '0',  '0',  '0',  '0',  'Z', 0x18, 0x0F, '9', '9', '9', '9', '1',
                                         '2',  '3',  '1',  '2',  '3', '5',  '9',  '5', '9', 'Z'};
  // BasicConstraints critical cA TRUE; KeyUsage critical keyCertSign | cRLSign.
  static constexpr uint8_t CA_EXTENSIONS[] = {0x30, 0x0F, 0x06, 0x03, 0x55, 0x1D, 0x13, 0x01, 0x01, 0xFF, 0x04,
                                              0x05, 0x30, 0x03, 0x01, 0x01, 0xFF, 0x30, 0x0E, 0x06, 0x03, 0x55,
                                              0x1D, 0x0F, 0x01, 0x01, 0xFF, 0x04, 0x04, 0x03, 0x02, 0x01, 0x06};
  static constexpr uint8_t SUBJECT_KEY_ID_OID[] = {0x06, 0x03, 0x55, 0x1D, 0x0E};
  static constexpr uint8_t NO_SIGNATURE[] = {0x03, 0x02, 0x00, 0x00};
  const uint8_t* algorithm = nullptr;
  size_t algorithmLength = 0;
  if (name == nullptr || key == nullptr || keyIdLength > kMaxKeyId ||
      !algorithmFor(key, keyLength, &algorithm, &algorithmLength))
    return 0;

  const size_t keyIdOctets = 2 + keyIdLength;                             // OCTET STRING keyId
  const size_t keyIdValue = headerLength(keyIdOctets) + keyIdOctets;      // extnValue
  const size_t keyIdExtension = sizeof(SUBJECT_KEY_ID_OID) + keyIdValue;  // SEQUENCE content
  const size_t keyIdTotal = keyIdLength > 0 ? 2 + keyIdExtension : 0;     // (< 0x80)
  const size_t extensionList = sizeof(CA_EXTENSIONS) + keyIdTotal;        // SEQUENCE content
  const size_t extensions = headerLength(extensionList) + extensionList;  // [3] content
  const size_t tbs = sizeof(VERSION_3_SERIAL_1) + algorithmLength + nameLength + sizeof(VALIDITY) + nameLength +
                     keyLength + headerLength(extensions) + extensions;
  const size_t certificate = headerLength(tbs) + tbs + algorithmLength + sizeof(NO_SIGNATURE);
  const size_t total = headerLength(certificate) + certificate;
  if (out == nullptr || capacity < total) return total;

  Writer w{out, capacity};
  w.header(SEQUENCE, certificate);
  w.header(SEQUENCE, tbs);
  w.bytes(VERSION_3_SERIAL_1, sizeof(VERSION_3_SERIAL_1));
  w.bytes(algorithm, algorithmLength);
  w.bytes(name, nameLength);  // issuer: self-issued
  w.bytes(VALIDITY, sizeof(VALIDITY));
  w.bytes(name, nameLength);  // subject
  w.bytes(key, keyLength);
  w.header(0xA3, extensions);
  w.header(SEQUENCE, extensionList);
  w.bytes(CA_EXTENSIONS, sizeof(CA_EXTENSIONS));
  if (keyIdLength > 0) {
    w.header(SEQUENCE, keyIdExtension);
    w.bytes(SUBJECT_KEY_ID_OID, sizeof(SUBJECT_KEY_ID_OID));
    w.header(OCTET_STRING, keyIdOctets);
    w.header(OCTET_STRING, keyIdLength);
    w.bytes(keyId, keyIdLength);
  }
  w.bytes(algorithm, algorithmLength);
  w.bytes(NO_SIGNATURE, sizeof(NO_SIGNATURE));
  return w.at == total ? total : 0;
}

bool signatureAlgorithmAccepted(const uint8_t* oid, const size_t length) {
  struct Oid {
    uint8_t length;
    uint8_t bytes[9];
  };
  static constexpr Oid ACCEPTED[] = {
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0B}},  // sha256WithRSAEncryption
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0C}},  // sha384WithRSAEncryption
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0D}},  // sha512WithRSAEncryption
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0A}},  // RSASSA-PSS (hash checked by wolfSSL)
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02}},        // ecdsa-with-SHA256
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x03}},        // ecdsa-with-SHA384
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x04}},        // ecdsa-with-SHA512
      {3, {0x2B, 0x65, 0x70}},                                      // Ed25519
  };
  if (oid == nullptr) return false;
  for (const Oid& accepted : ACCEPTED) {
    if (accepted.length == length && memcmp(accepted.bytes, oid, length) == 0) return true;
  }
  return false;
}

void setBundle(const RootBundle& bundle) { s_bundle = bundle; }
const RootBundle& bundle() { return s_bundle; }

namespace {
void copyLabel(const char* label, char* out, const size_t capacity) {
  if (capacity == 0) return;
  strncpy(out, label, capacity - 1);
  out[capacity - 1] = '\0';
}

bool oidIs(const uint8_t* oid, const size_t length, const uint8_t* expected, const size_t expectedLength) {
  return length == expectedLength && memcmp(oid, expected, length) == 0;
}

// Notes one certificate of the chain being verified; the server's own (depth 0) comes last
// and publishes the chain.
void recordChainCertificate(const int depth, const int count, const CertificateNames& names) {
  std::lock_guard<std::mutex> lock(s_chainMutex);
  if (depth == count - 1) {
    const uint32_t serial = s_chain.serial;
    s_chainPending = ChainKeys{};
    s_chainPending.serial = serial;
  }
  if (depth >= 0 && static_cast<size_t>(depth) < kChainKeysShown) {
    describePublicKey(names.publicKey, names.publicKeyLength, s_chainPending.key[depth],
                      sizeof(s_chainPending.key[depth]));
    describeSignatureAlgorithm(names.signatureAlgorithm, names.signatureAlgorithmLength,
                               s_chainPending.signature[depth], sizeof(s_chainPending.signature[depth]));
  }
  if (depth == 0) {
    s_chainPending.certificates = static_cast<uint8_t>(count > 255 ? 255 : count);
    s_chainPending.serial = s_chain.serial + 1;
    s_chain = s_chainPending;
  }
}
}  // namespace

void describePublicKey(const uint8_t* spki, const size_t length, char* out, const size_t capacity) {
  static constexpr uint8_t P256[] = {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07};
  static constexpr uint8_t P384[] = {0x2B, 0x81, 0x04, 0x00, 0x22};
  static constexpr uint8_t P521[] = {0x2B, 0x81, 0x04, 0x00, 0x23};
  static constexpr uint8_t ED25519[] = {0x2B, 0x65, 0x70};
  copyLabel("?", out, capacity);
  // SubjectPublicKeyInfo ::= SEQUENCE { AlgorithmIdentifier SEQUENCE { OID, parameters }, BIT STRING }
  Element outer, algorithm, oid;
  if (spki == nullptr || !readElement(spki, length, 0, outer) || outer.tag != SEQUENCE || outer.total() > length)
    return;
  const size_t end = outer.total();
  if (!readElement(spki, end, outer.header, algorithm) || algorithm.tag != SEQUENCE) return;
  const size_t algorithmEnd = outer.header + algorithm.total();
  const size_t oidAt = outer.header + algorithm.header;
  if (!readElement(spki, algorithmEnd, oidAt, oid) || oid.tag != OID_TAG) return;
  const uint8_t* oidValue = spki + oidAt + oid.header;
  if (oidIs(oidValue, oid.length, ED25519, sizeof(ED25519))) {
    copyLabel("Ed25519", out, capacity);
  } else if (oidIs(oidValue, oid.length, EC_PUBLIC_KEY, sizeof(EC_PUBLIC_KEY))) {
    Element curve;
    const size_t curveAt = oidAt + oid.total();
    if (!readElement(spki, algorithmEnd, curveAt, curve) || curve.tag != OID_TAG) return;
    const uint8_t* curveValue = spki + curveAt + curve.header;
    if (oidIs(curveValue, curve.length, P256, sizeof(P256)))
      copyLabel("P-256", out, capacity);
    else if (oidIs(curveValue, curve.length, P384, sizeof(P384)))
      copyLabel("P-384", out, capacity);
    else if (oidIs(curveValue, curve.length, P521, sizeof(P521)))
      copyLabel("P-521", out, capacity);
    else
      copyLabel("EC", out, capacity);
  } else if (oidIs(oidValue, oid.length, RSA_ENCRYPTION, sizeof(RSA_ENCRYPTION))) {
    copyLabel("RSA", out, capacity);
    // BIT STRING { 0 unused bits, RSAPublicKey SEQUENCE { INTEGER modulus, INTEGER exponent } }
    Element bits, key, modulus;
    if (!readElement(spki, end, algorithmEnd, bits) || bits.tag != 0x03 || bits.length < 1) return;
    const size_t keyAt = algorithmEnd + bits.header + 1;
    if (!readElement(spki, end, keyAt, key) || key.tag != SEQUENCE) return;
    const size_t modulusAt = keyAt + key.header;
    if (!readElement(spki, end, modulusAt, modulus) || modulus.tag != 0x02 || modulus.length == 0) return;
    size_t bytes = modulus.length;
    if (spki[modulusAt + modulus.header] == 0 && bytes > 1) bytes--;  // sign byte
    if (capacity > 0) snprintf(out, capacity, "RSA-%u", static_cast<unsigned>(bytes * 8));
  }
}

void describeSignatureAlgorithm(const uint8_t* oid, const size_t length, char* out, const size_t capacity) {
  struct Known {
    uint8_t length;
    uint8_t bytes[9];
    const char* label;
  };
  static const Known known[] = {
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x05}, "rsa-sha1"},
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0B}, "rsa-sha256"},
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0C}, "rsa-sha384"},
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0D}, "rsa-sha512"},
      {9, {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x0A}, "rsa-pss"},
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02}, "ecdsa-sha256"},
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x03}, "ecdsa-sha384"},
      {8, {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x04}, "ecdsa-sha512"},
      {3, {0x2B, 0x65, 0x70}, "ed25519"},
  };
  for (const Known& entry : known) {
    if (oid != nullptr && oidIs(oid, length, entry.bytes, entry.length)) {
      copyLabel(entry.label, out, capacity);
      return;
    }
  }
  copyLabel("?", out, capacity);
}

ChainKeys lastChainKeys() {
  std::lock_guard<std::mutex> lock(s_chainMutex);
  return s_chain;
}

void formatChainKeys(const ChainKeys& chain, char* out, const size_t capacity) {
  if (capacity == 0) return;
  out[0] = '\0';
  size_t used = 0;
  const size_t shown = chain.certificates < kChainKeysShown ? chain.certificates : kChainKeysShown;
  for (size_t i = 0; i < shown && used < capacity; ++i) {
    const int written =
        snprintf(out + used, capacity - used, "%s%s %s", i == 0 ? "" : " < ", chain.key[i], chain.signature[i]);
    if (written < 0) break;
    used += static_cast<size_t>(written);
  }
}

int verifyCallback(const int preverify, WOLFSSL_X509_STORE_CTX* store) {
  if (store == nullptr || store->certs == nullptr) return preverify;
  const int count = store->totalCerts;
  int current = store->error_depth;
  if (current < 0 || current >= count) return preverify;
  {
    CertificateNames seen;
    if (readCertificateNames(store->certs[current].buffer, store->certs[current].length, seen))
      recordChainCertificate(current, count, seen);
  }
  if (preverify) {
    CertificateNames names;
    if (!readCertificateNames(store->certs[current].buffer, store->certs[current].length, names)) return 0;
    const bool selfIssued =
        names.subjectLength == names.issuerLength && memcmp(names.subject, names.issuer, names.issuerLength) == 0;
    if (selfIssued) return 1;
    return signatureAlgorithmAccepted(names.signatureAlgorithm, names.signatureAlgorithmLength) && !names.notForServers
               ? 1
               : 0;
  }
  auto* missing = static_cast<MissingRoot*>(store->userCtx);
  if (missing == nullptr || !noSignerError(store->error)) return preverify;
  // From the certificate that has no signer, follow the chain the server sent (issuer Name to
  // subject Name) up to the first certificate whose issuer is a bundle root.
  for (int hop = 0; hop < count; ++hop) {
    CertificateNames names;
    if (!readCertificateNames(store->certs[current].buffer, store->certs[current].length, names)) break;
    const uint8_t* key = nullptr;
    size_t keyLength = 0;
    if (findRoot(s_bundle, names.issuer, names.issuerLength, &key, &keyLength)) {
      missing->found = true;
      missing->root = LearnedRoot{};
      missing->root.nameHash = nameHash(names.issuer, names.issuerLength);
      if (names.authorityKeyIdLength <= kMaxKeyId) {
        missing->root.keyIdLength = static_cast<uint8_t>(names.authorityKeyIdLength);
        if (names.authorityKeyIdLength > 0)
          memcpy(missing->root.keyId, names.authorityKeyId, names.authorityKeyIdLength);
      }
      break;
    }
    int next = -1;
    for (int i = 0; i < count && next < 0; ++i) {
      CertificateNames other;
      if (i != current && readCertificateNames(store->certs[i].buffer, store->certs[i].length, other) &&
          other.subjectLength == names.issuerLength && memcmp(other.subject, names.issuer, names.issuerLength) == 0)
        next = i;
    }
    if (next < 0) break;
    current = next;
  }
  return preverify;
}

bool learn(const MissingRoot& missing) {
  if (!missing.found) return false;
  std::lock_guard<std::mutex> lock(s_learnedMutex);
  for (size_t i = 0; i < s_learnedCount; ++i) {
    if (sameRoot(s_learned[i], missing.root)) return false;
  }
  s_learned[s_nextSlot] = missing.root;
  s_nextSlot = (s_nextSlot + 1) % kMaxLearned;
  if (s_learnedCount < kMaxLearned) ++s_learnedCount;
  return true;
}

int loadLearnedAnchors(WOLFSSL_CTX* ctx) {
  if (ctx == nullptr) return 0;
  LearnedRoot learned[kMaxLearned];
  const size_t count = learnedRoots(learned, kMaxLearned);
  int loaded = 0;
  for (size_t i = 0; i < count; ++i) {
    // Names whose hash matches (a collision only loads one more bundle root, which is trusted
    // anyway).
    forEachRoot(
        s_bundle, [&](const uint8_t* name, const size_t nameLength, const uint8_t* key, const size_t keyLength) {
          if (nameHash(name, nameLength) != learned[i].nameHash) return false;
          const size_t size =
              buildAnchor(name, nameLength, key, keyLength, learned[i].keyId, learned[i].keyIdLength, nullptr, 0);
          if (size == 0) return false;
          // At most ~800 bytes (RSA 4096 key and a long Name), freed once wolfSSL has parsed it.
          auto anchor = makeUniqueNoThrow<uint8_t[]>(size);
          if (!anchor) return false;
          if (buildAnchor(name, nameLength, key, keyLength, learned[i].keyId, learned[i].keyIdLength, anchor.get(),
                          size) == size &&
              wolfSSL_CTX_load_verify_buffer(ctx, anchor.get(), static_cast<long>(size), WOLFSSL_FILETYPE_ASN1) ==
                  WOLFSSL_SUCCESS)
            ++loaded;
          return false;
        });
  }
  return loaded;
}

size_t learnedRoots(LearnedRoot* out, const size_t capacity) {
  std::lock_guard<std::mutex> lock(s_learnedMutex);
  const size_t count = s_learnedCount < capacity ? s_learnedCount : capacity;
  for (size_t i = 0; i < count; ++i) out[i] = s_learned[i];
  return count;
}

void restoreLearnedRoots(const LearnedRoot* roots, const size_t count) {
  forgetLearnedRoots();
  for (size_t i = 0; i < count; ++i) {
    MissingRoot missing;
    missing.found = true;
    missing.root = roots[i];
    if (missing.root.keyIdLength > kMaxKeyId) continue;
    learn(missing);
  }
}

namespace {
constexpr uint32_t kRecordMagic = 0x544C5352;  // "TLSR"

uint32_t crc32(const uint8_t* data, const size_t length) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

uint32_t recordCrc(const LearnedRootsRecord& record) {
  // Every byte before the CRC, padding included: saveLearnedRoots() zeroes the whole record.
  return crc32(reinterpret_cast<const uint8_t*>(&record), offsetof(LearnedRootsRecord, crc));
}
}  // namespace

void saveLearnedRoots(LearnedRootsRecord& record) {
  LearnedRoot roots[kMaxLearned];
  const size_t count = learnedRoots(roots, kMaxLearned);
  memset(&record, 0, sizeof(record));
  record.magic = kRecordMagic;
  record.count = static_cast<uint32_t>(count);
  for (size_t i = 0; i < count; ++i) record.roots[i] = roots[i];
  record.crc = recordCrc(record);
}

bool restoreLearnedRoots(const LearnedRootsRecord& record) {
  bool valid = record.magic == kRecordMagic && record.count <= kMaxLearned && record.crc == recordCrc(record);
  for (size_t i = 0; valid && i < record.count; ++i) valid = record.roots[i].keyIdLength <= kMaxKeyId;
  if (!valid) {
    forgetLearnedRoots();
    return false;
  }
  restoreLearnedRoots(record.roots, record.count);
  return true;
}

void forgetLearnedRoots() {
  std::lock_guard<std::mutex> lock(s_learnedMutex);
  s_learnedCount = 0;
  s_nextSlot = 0;
}

namespace {
struct ExtraRoot {
  size_t offset;
  size_t length;  // DER
};
std::mutex s_extraMutex;
std::string s_extraBytes;  // every kept certificate, one after the other
ExtraRoot s_extraRoots[kMaxExtraRoots];
size_t s_extraCount = 0;

constexpr char kPemBegin[] = "-----BEGIN CERTIFICATE-----";
constexpr char kPemEnd[] = "-----END CERTIFICATE-----";

// Dates are not checked on a root the user copied (DATE_ERR_OKAY): the card is read at boot,
// possibly before the clock is set, and a trust anchor's own dates are not part of a path
// (RFC 5280 6.1); the server's chain keeps every date check.
bool loadsAsRoot(WOLFSSL_CTX* ctx, const uint8_t* data, const size_t length, const int format) {
  return wolfSSL_CTX_load_verify_buffer_ex(ctx, data, static_cast<long>(length), format, 0,
                                           WOLFSSL_LOAD_FLAG_DATE_ERR_OKAY) == WOLFSSL_SUCCESS;
}
}  // namespace

ExtraRootFile addExtraRootFile(const uint8_t* data, const size_t length) {
  ExtraRootFile result;
  if (data == nullptr || length == 0) {
    result.refused = 1;
    return result;
  }
  std::lock_guard<std::mutex> lock(s_extraMutex);
  if (length > kMaxExtraRootFileBytes || s_extraBytes.size() + length > kMaxExtraRootBytes) {
    result.tooLarge = true;
    return result;
  }
  wolfSSL_Init();
  // A scratch context, so that wolfSSL's verdict on one certificate never depends on another.
  WOLFSSL_CTX* scratch = wolfSSL_CTX_new(wolfSSLv23_client_method());
  if (scratch == nullptr) {
    result.refused = 1;
    return result;
  }
  // Kept as DER: a quarter smaller than PEM, and no base64 to decode at each connection.
  auto der = makeUniqueNoThrow<uint8_t[]>(length);
  auto keep = [&](const size_t offset, const size_t size, const int format) {
    const uint8_t* bytes = data + offset;
    size_t derSize = size;
    if (format == WOLFSSL_FILETYPE_PEM) {
      const int converted =
          der ? wc_CertPemToDer(bytes, static_cast<int>(size), der.get(), static_cast<int>(length), CERT_TYPE) : -1;
      if (converted <= 0) {
        ++result.refused;
        return;
      }
      bytes = der.get();
      derSize = static_cast<size_t>(converted);
    }
    if (s_extraCount == kMaxExtraRoots || !loadsAsRoot(scratch, bytes, derSize, WOLFSSL_FILETYPE_ASN1)) {
      ++result.refused;
      return;
    }
    s_extraRoots[s_extraCount++] = {s_extraBytes.size(), derSize};
    s_extraBytes.append(reinterpret_cast<const char*>(bytes), derSize);
    ++result.kept;
  };
  const char* text = reinterpret_cast<const char*>(data);
  const std::string_view whole(text, length);
  size_t at = whole.find(kPemBegin);
  if (at == std::string_view::npos) {
    keep(0, length, WOLFSSL_FILETYPE_ASN1);  // no PEM block: one DER certificate, or nothing usable
  }
  while (at != std::string_view::npos) {
    const size_t next = whole.find(kPemBegin, at + 1);
    const size_t end = whole.find(kPemEnd, at);
    if (end == std::string_view::npos || (next != std::string_view::npos && end > next)) {
      ++result.refused;  // a block cut short: never borrow the next block's end
    } else {
      keep(at, end + sizeof(kPemEnd) - 1 - at, WOLFSSL_FILETYPE_PEM);
    }
    at = next;
  }
  wolfSSL_CTX_free(scratch);
  return result;
}

size_t extraRoots() {
  std::lock_guard<std::mutex> lock(s_extraMutex);
  return s_extraCount;
}

void forgetExtraRoots() {
  std::lock_guard<std::mutex> lock(s_extraMutex);
  s_extraBytes.clear();
  s_extraBytes.shrink_to_fit();
  s_extraCount = 0;
}

int loadExtraRoots(WOLFSSL_CTX* ctx) {
  if (ctx == nullptr) return 0;
  std::lock_guard<std::mutex> lock(s_extraMutex);
  int loaded = 0;
  for (size_t i = 0; i < s_extraCount; ++i) {
    const ExtraRoot& root = s_extraRoots[i];
    if (loadsAsRoot(ctx, reinterpret_cast<const uint8_t*>(s_extraBytes.data()) + root.offset, root.length,
                    WOLFSSL_FILETYPE_ASN1)) {
      ++loaded;
    }
  }
  return loaded;
}

}  // namespace tls_trust
