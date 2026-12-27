#include "TlsTrust.h"

#include <Memory.h>
#include <mbedtls/asn1write.h>
#include <mbedtls/oid.h>
#include <mbedtls/platform.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>

namespace tls_trust {
namespace {

RootBundle s_bundle;

std::mutex s_chainMutex;
ChainKeys s_chain;
ChainKeys s_chainPending;

struct ExtraRoot {
  size_t offset;  // in s_extraBytes, DER
  size_t length;
  size_t subjectOffset;  // the subject Name, from the start of the certificate
  size_t subjectLength;
};
std::mutex s_extraMutex;
std::string s_extraBytes;  // every kept certificate, one after the other
ExtraRoot s_extraRoots[kMaxExtraRoots];
size_t s_extraCount = 0;

uint32_t readU32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}

uint16_t readU16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

bool sameBytes(const uint8_t* a, const size_t aLength, const uint8_t* b, const size_t bLength) {
  return aLength == bLength && memcmp(a, b, aLength) == 0;
}

bool isEcKey(const uint8_t* spki, const size_t length) {
  static constexpr uint8_t EC_PUBLIC_KEY[] = {0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01};
  // SEQUENCE { SEQUENCE { OID...: the algorithm starts within the first bytes.
  const uint8_t* end = spki + std::min<size_t>(length, 8 + sizeof(EC_PUBLIC_KEY));
  return std::search(spki, end, std::begin(EC_PUBLIC_KEY), std::end(EC_PUBLIC_KEY)) != end;
}

// A certificate being trusted, not verified: self-issued, CA, valid from 2000 to 9999 (the
// bundle carries no dates), with an empty signature. Mbed TLS writes DER backwards from `end`.
// Returns its first byte, or null when it does not fit.
uint8_t* writeAnchor(uint8_t* start, uint8_t* end, const uint8_t* name, const size_t nameLength, const uint8_t* key,
                     const size_t keyLength) {
  static constexpr uint8_t ECDSA_SHA256[] = {0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02};
  static constexpr uint8_t RSA_SHA256[] = {0x30, 0x0D, 0x06, 0x09, 0x2A, 0x86, 0x48, 0x86,
                                           0xF7, 0x0D, 0x01, 0x01, 0x0B, 0x05, 0x00};
  static constexpr uint8_t VERSION_3_SERIAL_1[] = {0xA0, 0x03, 0x02, 0x01, 0x02, 0x02, 0x01, 0x01};
  static constexpr char VALIDITY[] =
      "\x30\x20\x17\x0D"
      "000101000000Z"
      "\x18\x0F"
      "99991231235959Z";
  // [3] { SEQUENCE { BasicConstraints critical CA:TRUE, KeyUsage critical keyCertSign | cRLSign } }
  static constexpr uint8_t CA_EXTENSIONS[] = {
      0xA3, 0x23, 0x30, 0x21, 0x30, 0x0F, 0x06, 0x03, 0x55, 0x1D, 0x13, 0x01, 0x01, 0xFF, 0x04, 0x05, 0x30, 0x03, 0x01,
      0x01, 0xFF, 0x30, 0x0E, 0x06, 0x03, 0x55, 0x1D, 0x0F, 0x01, 0x01, 0xFF, 0x04, 0x04, 0x03, 0x02, 0x01, 0x06};
  static constexpr uint8_t NO_SIGNATURE[] = {0x03, 0x02, 0x00, 0x00};

  const bool ec = isEcKey(key, keyLength);
  const uint8_t* algorithm = ec ? ECDSA_SHA256 : RSA_SHA256;
  const size_t algorithmLength = ec ? sizeof(ECDSA_SHA256) : sizeof(RSA_SHA256);
  uint8_t* at = end;
  bool fits = true;
  const auto put = [&](const void* bytes, const size_t length) {
    fits = fits && mbedtls_asn1_write_raw_buffer(&at, start, static_cast<const uint8_t*>(bytes), length) >= 0;
  };
  const auto wrap = [&](const uint8_t* contentEnd) {
    fits = fits && mbedtls_asn1_write_len(&at, start, contentEnd - at) >= 0 &&
           mbedtls_asn1_write_tag(&at, start, MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE) >= 0;
  };
  put(NO_SIGNATURE, sizeof(NO_SIGNATURE));
  put(algorithm, algorithmLength);
  const uint8_t* tbsEnd = at;
  put(CA_EXTENSIONS, sizeof(CA_EXTENSIONS));
  put(key, keyLength);
  put(name, nameLength);  // subject
  put(VALIDITY, sizeof(VALIDITY) - 1);
  put(name, nameLength);  // issuer
  put(algorithm, algorithmLength);
  put(VERSION_3_SERIAL_1, sizeof(VERSION_3_SERIAL_1));
  wrap(tbsEnd);
  wrap(end);
  return fits ? at : nullptr;
}

// Appends one DER certificate to `list`, created when empty.
bool append(mbedtls_x509_crt** list, const uint8_t* der, const size_t length) {
  mbedtls_x509_crt* head = *list;
  if (head == nullptr) {
    head = static_cast<mbedtls_x509_crt*>(mbedtls_calloc(1, sizeof(mbedtls_x509_crt)));
    if (head == nullptr) return false;
    mbedtls_x509_crt_init(head);
  }
  const bool parsed = mbedtls_x509_crt_parse_der(head, der, length) == 0;
  if (parsed) {
    *list = head;
  } else if (*list == nullptr) {
    mbedtls_x509_crt_free(head);
    mbedtls_free(head);
  }
  return parsed;
}

bool isExtraRoot(const mbedtls_x509_crt& certificate) {
  std::lock_guard<std::mutex> lock(s_extraMutex);
  const auto* bytes = reinterpret_cast<const uint8_t*>(s_extraBytes.data());
  return std::any_of(s_extraRoots, s_extraRoots + s_extraCount, [&](const ExtraRoot& root) {
    return sameBytes(bytes + root.offset, root.length, certificate.raw.p, certificate.raw.len);
  });
}

void describeKey(const mbedtls_x509_crt& certificate, char* out, const size_t capacity) {
  snprintf(out, capacity, isEcKey(certificate.pk_raw.p, certificate.pk_raw.len) ? "P-%u" : "RSA-%u",
           static_cast<unsigned>(mbedtls_pk_get_bitlen(&certificate.pk)));
}

void describeSignature(const mbedtls_x509_crt& certificate, char* out, const size_t capacity) {
  struct Known {
    const char* oid;
    const char* label;
  };
  static constexpr Known KNOWN[] = {
      {"\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0B", "rsa-sha256"}, {"\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0C", "rsa-sha384"},
      {"\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0D", "rsa-sha512"}, {"\x2A\x86\x48\x86\xF7\x0D\x01\x01\x0A", "rsa-pss"},
      {"\x2A\x86\x48\xCE\x3D\x04\x03\x02", "ecdsa-sha256"},   {"\x2A\x86\x48\xCE\x3D\x04\x03\x03", "ecdsa-sha384"},
      {"\x2A\x86\x48\xCE\x3D\x04\x03\x04", "ecdsa-sha512"},
  };
  const auto* known = std::find_if(std::begin(KNOWN), std::end(KNOWN), [&](const Known& entry) {
    return sameBytes(reinterpret_cast<const uint8_t*>(entry.oid), strlen(entry.oid), certificate.sig_oid.p,
                     certificate.sig_oid.len);
  });
  snprintf(out, capacity, "%s", known == std::end(KNOWN) ? "?" : known->label);
}

// Notes one certificate of the chain; the server's own (depth 0) comes last and publishes it.
void recordKeys(const mbedtls_x509_crt& certificate, const int depth) {
  std::lock_guard<std::mutex> lock(s_chainMutex);
  if (static_cast<size_t>(depth) < kChainKeysShown) {
    describeKey(certificate, s_chainPending.key[depth], sizeof(s_chainPending.key[depth]));
    describeSignature(certificate, s_chainPending.signature[depth], sizeof(s_chainPending.signature[depth]));
  }
  ++s_chainPending.certificates;
  if (depth == 0) {
    s_chainPending.serial = s_chain.serial + 1;
    s_chain = s_chainPending;
    s_chainPending = ChainKeys{};
  }
}

}  // namespace

void setBundle(const RootBundle& bundle) { s_bundle = bundle; }

bool findRoot(const RootBundle& bundle, const uint8_t* name, const size_t nameLength, const uint8_t** key,
              size_t* keyLength) {
  if (name == nullptr || bundle.data == nullptr || bundle.size < 4) return false;
  const uint32_t tableSize = readU32(bundle.data);
  if (tableSize == 0 || tableSize % 4 != 0 || tableSize > bundle.size) return false;
  bool found = false;
  for (uint32_t entry = 0; entry < tableSize; entry += 4) {
    const uint32_t at = readU32(bundle.data + entry);
    if (at < tableSize || static_cast<size_t>(at) + 4 > bundle.size) return false;
    const size_t entryName = readU16(bundle.data + at);
    const size_t entryKey = readU16(bundle.data + at + 2);
    if (static_cast<size_t>(at) + 4 + entryName + entryKey > bundle.size) return false;
    if (!found && sameBytes(bundle.data + at + 4, entryName, name, nameLength)) {
      *key = bundle.data + at + 4 + entryName;
      *keyLength = entryKey;
      found = true;  // the rest is still checked: a damaged bundle vouches for nobody
    }
  }
  return found;
}

int trustedCa(void*, const mbedtls_x509_crt* child, mbedtls_x509_crt** candidates) {
  *candidates = nullptr;
  const uint8_t* issuer = child->issuer_raw.p;
  const size_t issuerLength = child->issuer_raw.len;
  {
    std::lock_guard<std::mutex> lock(s_extraMutex);
    const auto* bytes = reinterpret_cast<const uint8_t*>(s_extraBytes.data());
    for (size_t i = 0; i < s_extraCount; ++i) {
      const ExtraRoot& root = s_extraRoots[i];
      if (sameBytes(bytes + root.offset + root.subjectOffset, root.subjectLength, issuer, issuerLength))
        append(candidates, bytes + root.offset, root.length);
    }
  }
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  if (findRoot(s_bundle, issuer, issuerLength, &key, &keyLength)) {
    constexpr size_t kAnchorOverhead = 160;  // everything but the Name, written twice, and the key
    const size_t capacity = 2 * issuerLength + keyLength + kAnchorOverhead;
    auto buffer = makeUniqueNoThrow<uint8_t[]>(capacity);
    if (buffer) {
      uint8_t* end = buffer.get() + capacity;
      const uint8_t* anchor = writeAnchor(buffer.get(), end, issuer, issuerLength, key, keyLength);
      if (anchor) append(candidates, anchor, end - anchor);
    }
  }
  return 0;
}

int verifyCertificate(void*, mbedtls_x509_crt* certificate, const int depth, uint32_t* flags) {
  const bool selfIssued = sameBytes(certificate->subject_raw.p, certificate->subject_raw.len, certificate->issuer_raw.p,
                                    certificate->issuer_raw.len);
  if (depth == 0 || !selfIssued) recordKeys(*certificate, depth);
  if (depth > 0 && !selfIssued &&
      mbedtls_x509_crt_check_extended_key_usage(certificate, MBEDTLS_OID_SERVER_AUTH,
                                                MBEDTLS_OID_SIZE(MBEDTLS_OID_SERVER_AUTH)) != 0) {
    *flags |= MBEDTLS_X509_BADCERT_EXT_KEY_USAGE;
  }
  if (*flags != 0 && isExtraRoot(*certificate)) {
    if (depth > 0) {
      *flags &= ~(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE);
    } else {
      *flags &= ~MBEDTLS_X509_BADCERT_NOT_TRUSTED;
    }
  }
  return 0;
}

ChainKeys lastChainKeys() {
  std::lock_guard<std::mutex> lock(s_chainMutex);
  return s_chain;
}

void formatChainKeys(const ChainKeys& chain, char* out, const size_t capacity) {
  if (capacity == 0) return;
  out[0] = '\0';
  size_t used = 0;
  const size_t shown = std::min<size_t>(chain.certificates, kChainKeysShown);
  for (size_t i = 0; i < shown && used < capacity; ++i) {
    const int written =
        snprintf(out + used, capacity - used, "%s%s %s", i == 0 ? "" : " < ", chain.key[i], chain.signature[i]);
    if (written < 0) break;
    used += static_cast<size_t>(written);
  }
}

ExtraRootFile addExtraRootFile(const uint8_t* data, const size_t length) {
  static constexpr char PEM_BEGIN[] = "-----BEGIN CERTIFICATE-----";
  static constexpr char PEM_END[] = "-----END CERTIFICATE-----";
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
  if (psa_crypto_init() != PSA_SUCCESS) {
    result.refused = 1;
    return result;
  }
  // `bytes` is one DER certificate, or one PEM block with its final NUL.
  const auto keep = [&](const char* bytes, const size_t size) {
    mbedtls_x509_crt certificate;
    mbedtls_x509_crt_init(&certificate);
    if (s_extraCount < kMaxExtraRoots &&
        mbedtls_x509_crt_parse(&certificate, reinterpret_cast<const uint8_t*>(bytes), size) == 0) {
      s_extraRoots[s_extraCount++] = {s_extraBytes.size(), certificate.raw.len,
                                      static_cast<size_t>(certificate.subject_raw.p - certificate.raw.p),
                                      certificate.subject_raw.len};
      s_extraBytes.append(reinterpret_cast<const char*>(certificate.raw.p), certificate.raw.len);
      ++result.kept;
    } else {
      ++result.refused;
    }
    mbedtls_x509_crt_free(&certificate);
  };
  const std::string_view whole(reinterpret_cast<const char*>(data), length);
  size_t at = whole.find(PEM_BEGIN);
  if (at == std::string_view::npos) keep(whole.data(), length);  // one DER certificate, or nothing usable
  while (at != std::string_view::npos) {
    const size_t next = whole.find(PEM_BEGIN, at + 1);
    const size_t end = whole.find(PEM_END, at);
    if (end == std::string_view::npos || (next != std::string_view::npos && end > next)) {
      ++result.refused;  // a block cut short: never borrow the next block's end
    } else {
      const std::string block(whole.substr(at, end + sizeof(PEM_END) - 1 - at));
      keep(block.c_str(), block.size() + 1);
    }
    at = next;
  }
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

}  // namespace tls_trust
