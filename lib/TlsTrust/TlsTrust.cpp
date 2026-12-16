#include "TlsTrust.h"

#include <wolfssl/ssl.h>
#include <wolfssl/wolfcrypt/asn.h>
#include <wolfssl/wolfcrypt/error-crypt.h>

#include <cstring>
#include <ctime>
#include <initializer_list>

namespace tls_trust {
namespace {

RootBundle s_bundle;

uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

uint16_t readU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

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
constexpr uint8_t BIT_STRING = 0x03;
constexpr uint8_t OID_TAG = 0x06;
constexpr uint8_t RSA_ENCRYPTION[] = {0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01};
constexpr uint8_t EC_PUBLIC_KEY[] = {0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01};

// The key in the form wc_CheckCertSigPubKey expects: for RSA the RSAPublicKey inside the
// BIT STRING, for ECC the whole SubjectPublicKeyInfo (as wolfSSL stores a signer's key).
bool keyForSignatureCheck(const uint8_t* spki, const size_t size, const uint8_t** key, size_t* keyLength, int* keyOid) {
  Element outer, algorithm, oid, bits;
  if (!readElement(spki, size, 0, outer) || outer.tag != SEQUENCE || outer.total() != size) return false;
  const size_t algorithmAt = outer.header;
  if (!readElement(spki, size, algorithmAt, algorithm) || algorithm.tag != SEQUENCE) return false;
  const size_t oidAt = algorithmAt + algorithm.header;
  if (!readElement(spki, size, oidAt, oid) || oid.tag != OID_TAG) return false;
  const uint8_t* oidBytes = spki + oidAt + oid.header;
  const size_t bitsAt = algorithmAt + algorithm.total();
  if (!readElement(spki, size, bitsAt, bits) || bits.tag != BIT_STRING || bits.length < 2) return false;
  if (oid.length == sizeof(RSA_ENCRYPTION) && memcmp(oidBytes, RSA_ENCRYPTION, sizeof(RSA_ENCRYPTION)) == 0) {
    // Skip the BIT STRING's unused-bits byte.
    *key = spki + bitsAt + bits.header + 1;
    *keyLength = bits.length - 1;
    *keyOid = RSAk;
    return true;
  }
  if (oid.length == sizeof(EC_PUBLIC_KEY) && memcmp(oidBytes, EC_PUBLIC_KEY, sizeof(EC_PUBLIC_KEY)) == 0) {
    *key = spki;
    *keyLength = size;
    *keyOid = ECDSAk;
    return true;
  }
  return false;
}

// "YYMMDDHHMMSSZ" (UTCTime) or "YYYYMMDDHHMMSSZ" (GeneralizedTime) as YYYYMMDDHHMMSS.
bool readTime(const uint8_t* element, const Element& time, uint64_t& out) {
  const uint8_t* text = element + time.header;
  size_t digits = 0;
  if (time.tag == 0x17 && time.length == 13) {
    digits = 12;
  } else if (time.tag == 0x18 && time.length == 15) {
    digits = 14;
  } else {
    return false;
  }
  if (text[digits] != 'Z') return false;
  uint64_t value = 0;
  for (size_t i = 0; i < digits; ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    value = value * 10 + static_cast<uint64_t>(text[i] - '0');
  }
  if (digits == 12) {
    // RFC 5280: a UTCTime year below 50 is 20YY, otherwise 19YY.
    const uint64_t year = value / 10000000000ULL;
    value += (year < 50 ? 2000 : 1900) * 10000000000ULL;
  }
  out = value;
  return true;
}

// The cA flag of a BasicConstraints extension found in the [3] extensions wrapper.
bool basicConstraintsCa(const uint8_t* data, const size_t size) {
  static constexpr uint8_t BASIC_CONSTRAINTS[] = {0x55, 0x1D, 0x13};
  Element list, extension, part;
  if (!readElement(data, size, 0, list) || list.tag != SEQUENCE) return false;
  for (size_t at = list.header; at < list.total(); at += extension.total()) {
    if (!readElement(data, size, at, extension) || extension.tag != SEQUENCE) return false;
    const size_t end = at + extension.total();
    size_t inner = at + extension.header;
    if (!readElement(data, end, inner, part) || part.tag != OID_TAG) return false;
    const bool isBasicConstraints =
        part.length == sizeof(BASIC_CONSTRAINTS) && memcmp(data + inner + part.header, BASIC_CONSTRAINTS, 3) == 0;
    inner += part.total();
    if (!readElement(data, end, inner, part)) return false;
    if (part.tag == 0x01) {  // critical
      inner += part.total();
      if (!readElement(data, end, inner, part)) return false;
    }
    if (!isBasicConstraints) continue;
    if (part.tag != 0x04) return false;  // extnValue OCTET STRING
    const uint8_t* value = data + inner + part.header;
    Element constraints, flag;
    if (!readElement(value, part.length, 0, constraints) || constraints.tag != SEQUENCE) return false;
    if (constraints.length == 0) return false;  // cA defaults to FALSE
    if (!readElement(value, part.length, constraints.header, flag) || flag.tag != 0x01 || flag.length != 1)
      return false;
    return value[constraints.header + flag.header] != 0;
  }
  return false;
}

// Now as YYYYMMDDHHMMSS (UTC), 0 when the clock is not set.
uint64_t utcNow() {
  const time_t now = time(nullptr);
  struct tm civil;
  if (now <= 0 || gmtime_r(&now, &civil) == nullptr) return 0;
  return static_cast<uint64_t>(civil.tm_year + 1900) * 10000000000ULL +
         static_cast<uint64_t>(civil.tm_mon + 1) * 100000000ULL + static_cast<uint64_t>(civil.tm_mday) * 1000000ULL +
         static_cast<uint64_t>(civil.tm_hour) * 10000ULL + static_cast<uint64_t>(civil.tm_min) * 100ULL +
         static_cast<uint64_t>(civil.tm_sec);
}

bool signedByKey(const uint8_t* certificate, const size_t length, const uint8_t* spki, const size_t spkiLength) {
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  int keyOid = 0;
  if (!keyForSignatureCheck(spki, spkiLength, &key, &keyLength, &keyOid)) return false;
  return wc_CheckCertSigPubKey(certificate, static_cast<word32>(length), nullptr, key, static_cast<word32>(keyLength),
                               keyOid) == 0;
}

}  // namespace

bool findRoot(const RootBundle& bundle, const uint8_t* name, const size_t nameLength, const uint8_t** key,
              size_t* keyLength) {
  if (bundle.data == nullptr || bundle.size < 4 || name == nullptr) return false;
  const uint32_t tableSize = readU32(bundle.data);
  if (tableSize == 0 || tableSize % 4 != 0 || tableSize > bundle.size) return false;
  for (uint32_t i = 0; i < tableSize / 4; ++i) {
    const uint32_t at = readU32(bundle.data + 4 * i);
    if (at < tableSize || static_cast<size_t>(at) + 4 > bundle.size) return false;
    const uint16_t entryNameLength = readU16(bundle.data + at);
    const uint16_t entryKeyLength = readU16(bundle.data + at + 2);
    if (static_cast<size_t>(at) + 4 + entryNameLength + entryKeyLength > bundle.size) return false;
    if (entryNameLength != nameLength || memcmp(bundle.data + at + 4, name, nameLength) != 0) continue;
    *key = bundle.data + at + 4 + entryNameLength;
    *keyLength = entryKeyLength;
    return true;
  }
  return false;
}

bool readCertificate(const uint8_t* certificate, const size_t length, CertificateFields& out) {
  // Certificate ::= SEQUENCE { tbsCertificate SEQUENCE { [0] version OPTIONAL, serialNumber,
  //   signature AlgorithmIdentifier, issuer Name, validity, subject Name, subjectPublicKeyInfo,
  //   [1] [2] OPTIONAL, [3] extensions OPTIONAL } ... }
  Element outer, tbs, field;
  if (certificate == nullptr || !readElement(certificate, length, 0, outer) || outer.tag != SEQUENCE ||
      outer.total() != length)
    return false;
  size_t at = outer.header;
  if (!readElement(certificate, length, at, tbs) || tbs.tag != SEQUENCE) return false;
  const size_t tbsEnd = at + tbs.total();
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
  Element validity, time;
  if (!readElement(certificate, tbsEnd, at, validity) || validity.tag != SEQUENCE) return false;
  size_t timeAt = at + validity.header;
  for (uint64_t* bound : {&out.notBefore, &out.notAfter}) {
    if (!readElement(certificate, tbsEnd, timeAt, time) || !readTime(certificate + timeAt, time, *bound)) return false;
    timeAt += time.total();
  }
  at += validity.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // subject
  out.subject = certificate + at;
  out.subjectLength = field.total();
  at += field.total();
  if (!readElement(certificate, tbsEnd, at, field) || field.tag != SEQUENCE) return false;  // subjectPublicKeyInfo
  out.publicKey = certificate + at;
  out.publicKeyLength = field.total();
  at += field.total();
  out.isCa = false;
  while (at < tbsEnd) {
    if (!readElement(certificate, tbsEnd, at, field)) return false;
    if (field.tag == 0xA3) out.isCa = basicConstraintsCa(certificate + at + field.header, field.length);
    at += field.total();
  }
  return true;
}

bool certificateIssuer(const uint8_t* certificate, const size_t length, const uint8_t** name, size_t* nameLength) {
  CertificateFields fields;
  if (!readCertificate(certificate, length, fields)) return false;
  *name = fields.issuer;
  *nameLength = fields.issuerLength;
  return true;
}

bool signedByBundleRoot(const RootBundle& bundle, const uint8_t* certificate, const size_t length) {
  CertificateFields fields;
  const uint8_t* spki = nullptr;
  size_t spkiLength = 0;
  return readCertificate(certificate, length, fields) &&
         findRoot(bundle, fields.issuer, fields.issuerLength, &spki, &spkiLength) &&
         signedByKey(certificate, length, spki, spkiLength);
}

bool chainEndsAtBundleRoot(const RootBundle& bundle, const ChainCertificate* chain, const size_t count,
                           const size_t start, const uint64_t now) {
  if (start >= count) return false;
  size_t current = start;
  // A path of at most kMaxIntermediates certificates the server sent, then a bundle root.
  for (size_t hop = 0; hop <= kMaxIntermediates; ++hop) {
    CertificateFields fields;
    if (!readCertificate(chain[current].data, chain[current].length, fields)) return false;
    // wolfSSL reports a missing signer before a bad date, so every certificate on the path,
    // the server's own included, has its validity period checked here.
    if (now == 0 || now < fields.notBefore || now > fields.notAfter) return false;
    if (signedByBundleRoot(bundle, chain[current].data, chain[current].length)) return true;
    // Otherwise the issuer must be another certificate of the chain: a CA, in its validity
    // period, whose key signed this one.
    bool found = false;
    for (size_t i = 0; i < count && !found; ++i) {
      if (i == current) continue;
      CertificateFields issuer;
      if (!readCertificate(chain[i].data, chain[i].length, issuer)) continue;
      if (issuer.subjectLength != fields.issuerLength ||
          memcmp(issuer.subject, fields.issuer, fields.issuerLength) != 0)
        continue;
      if (!issuer.isCa) continue;
      if (!signedByKey(chain[current].data, chain[current].length, issuer.publicKey, issuer.publicKeyLength)) continue;
      current = i;
      found = true;
    }
    if (!found) return false;
  }
  return false;
}

void setBundle(const RootBundle& bundle) { s_bundle = bundle; }
const RootBundle& bundle() { return s_bundle; }

int verifyCallback(const int preverify, WOLFSSL_X509_STORE_CTX* store) {
  if (preverify) return 1;
  if (store == nullptr || store->certs == nullptr) return 0;
#ifdef OPENSSL_COMPATIBLE_DEFAULTS
  const bool noSigner = store->error == WOLFSSL_X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY;
#else
  const bool noSigner = store->error == ASN_NO_SIGNER_E;
#endif
  // Any other error (host name, dates, signature, format) stays a refusal.
  if (!noSigner) return 0;
  const int depth = store->error_depth;
  if (depth < 0 || depth >= store->totalCerts || store->totalCerts > static_cast<int>(kMaxChain)) return 0;
  ChainCertificate chain[kMaxChain];
  for (int i = 0; i < store->totalCerts; ++i) chain[i] = {store->certs[i].buffer, store->certs[i].length};
  return chainEndsAtBundleRoot(s_bundle, chain, static_cast<size_t>(store->totalCerts), static_cast<size_t>(depth),
                               utcNow())
             ? 1
             : 0;
}

}  // namespace tls_trust
