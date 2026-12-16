// TlsTrust (beta.3 n° 2): real wolfSSL handshakes in memory between a test server and a
// client that starts with no root certificate, only tls_trust's learned anchors, its verify
// callback and a root bundle in ESP-IDF's layout (fixtures/make_fixtures.py). The client
// retries once after learning a bundle root, as SecureClient does on the device.
#include <gtest/gtest.h>
#include <wolfssl/ssl.h>

#include <cstddef>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "TlsTrust.h"

namespace {

std::vector<uint8_t> fixture(const std::string& name) {
  std::ifstream in(std::string(TLS_TRUST_FIXTURES) + "/" + name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string pem(const std::vector<uint8_t>& der) {
  static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string base64;
  for (size_t i = 0; i < der.size(); i += 3) {
    const uint32_t n =
        der[i] << 16 | (i + 1 < der.size() ? der[i + 1] << 8 : 0) | (i + 2 < der.size() ? der[i + 2] : 0);
    base64 += digits[n >> 18 & 63];
    base64 += digits[n >> 12 & 63];
    base64 += i + 1 < der.size() ? digits[n >> 6 & 63] : '=';
    base64 += i + 2 < der.size() ? digits[n & 63] : '=';
  }
  std::string out = "-----BEGIN CERTIFICATE-----\n";
  for (size_t i = 0; i < base64.size(); i += 64) out += base64.substr(i, 64) + "\n";
  return out + "-----END CERTIFICATE-----\n";
}

// Two byte queues: what the client sent and what the server sent.
struct Pipe {
  std::deque<uint8_t> toServer;
  std::deque<uint8_t> toClient;
};

struct End {
  std::deque<uint8_t>* in;
  std::deque<uint8_t>* out;
};

int receive(WOLFSSL*, char* buffer, int size, void* context) {
  auto* end = static_cast<End*>(context);
  if (end->in->empty()) return WOLFSSL_CBIO_ERR_WANT_READ;
  int n = 0;
  while (n < size && !end->in->empty()) {
    buffer[n++] = static_cast<char>(end->in->front());
    end->in->pop_front();
  }
  return n;
}

int send(WOLFSSL*, char* buffer, int size, void* context) {
  auto* end = static_cast<End*>(context);
  end->out->insert(end->out->end(), buffer, buffer + size);
  return size;
}

struct Attempt {
  bool connected = false;
  int error = 0;
  tls_trust::MissingRoot missing;
  int anchors = 0;
};

// `chain` is the leaf, then any intermediates, as the server sends them. `extraRoot` is a
// root loaded into the client's context, as one from the SD card would be.
Attempt attempt(const std::vector<std::string>& chain, const std::string& host, const std::string& extraRoot) {
  wolfSSL_Init();
  WOLFSSL_CTX* serverCtx = wolfSSL_CTX_new(wolfTLSv1_3_server_method());
  WOLFSSL_CTX* clientCtx = wolfSSL_CTX_new(wolfTLSv1_3_client_method());
  const auto key = fixture(chain[0] + ".key.der");
  std::string pemChain;
  for (const auto& name : chain) pemChain += pem(fixture(name + ".der"));
  EXPECT_EQ(wolfSSL_CTX_use_certificate_chain_buffer(serverCtx, reinterpret_cast<const unsigned char*>(pemChain.data()),
                                                     static_cast<long>(pemChain.size())),
            WOLFSSL_SUCCESS);
  EXPECT_EQ(wolfSSL_CTX_use_PrivateKey_buffer(serverCtx, key.data(), key.size(), WOLFSSL_FILETYPE_ASN1),
            WOLFSSL_SUCCESS);
  Attempt result;
  wolfSSL_CTX_set_verify(clientCtx, WOLFSSL_VERIFY_PEER, tls_trust::verifyCallback);
  result.anchors = tls_trust::loadLearnedAnchors(clientCtx);
  if (!extraRoot.empty()) {
    const auto root = fixture(extraRoot + ".der");
    EXPECT_EQ(wolfSSL_CTX_load_verify_buffer(clientCtx, root.data(), root.size(), WOLFSSL_FILETYPE_ASN1),
              WOLFSSL_SUCCESS);
  }
  for (WOLFSSL_CTX* ctx : {serverCtx, clientCtx}) {
    wolfSSL_CTX_SetIORecv(ctx, receive);
    wolfSSL_CTX_SetIOSend(ctx, send);
  }
  Pipe pipe;
  End serverEnd{&pipe.toServer, &pipe.toClient};
  End clientEnd{&pipe.toClient, &pipe.toServer};
  WOLFSSL* server = wolfSSL_new(serverCtx);
  WOLFSSL* client = wolfSSL_new(clientCtx);
  wolfSSL_SetIOReadCtx(server, &serverEnd);
  wolfSSL_SetIOWriteCtx(server, &serverEnd);
  wolfSSL_SetIOReadCtx(client, &clientEnd);
  wolfSSL_SetIOWriteCtx(client, &clientEnd);
  wolfSSL_SetCertCbCtx(client, &result.missing);
  wolfSSL_UseSNI(client, WOLFSSL_SNI_HOST_NAME, host.c_str(), static_cast<unsigned short>(host.size()));
  wolfSSL_check_domain_name(client, host.c_str());

  bool serverDone = false;
  for (int round = 0; round < 20; ++round) {
    const int c = wolfSSL_connect(client);
    if (c == WOLFSSL_SUCCESS) {
      result.connected = true;
      break;
    }
    const int clientError = wolfSSL_get_error(client, c);
    if (clientError != WOLFSSL_ERROR_WANT_READ && clientError != WOLFSSL_ERROR_WANT_WRITE) {
      result.error = clientError;
      break;
    }
    if (!serverDone) {
      const int s = wolfSSL_accept(server);
      serverDone = s == WOLFSSL_SUCCESS;
    }
  }
  wolfSSL_free(client);
  wolfSSL_free(server);
  wolfSSL_CTX_free(clientCtx);
  wolfSSL_CTX_free(serverCtx);
  return result;
}

struct Result {
  bool connected = false;
  int attempts = 0;
  int error = 0;
};

// One connection as SecureClient makes it: a second attempt only when the first one taught a
// new bundle root.
Result handshake(const std::vector<std::string>& chain, const std::string& host, const std::string& extraRoot = "") {
  Result result;
  for (int i = 0; i < 2; ++i) {
    const Attempt one = attempt(chain, host, extraRoot);
    ++result.attempts;
    result.connected = one.connected;
    result.error = one.error;
    if (one.connected || !tls_trust::learn(one.missing)) break;
  }
  return result;
}

class TlsTrust : public ::testing::Test {
 protected:
  void SetUp() override {
    bundle = fixture("bundle.bin");
    tls_trust::setBundle({bundle.data(), bundle.size()});
    tls_trust::forgetLearnedRoots();
  }
  void TearDown() override {
    tls_trust::forgetLearnedRoots();
    tls_trust::setBundle({});
  }
  std::vector<uint8_t> bundle;
};

TEST_F(TlsTrust, FindsARootByItsExactSubjectName) {
  const auto root = fixture("rsa_root.der");
  tls_trust::CertificateNames names;
  ASSERT_TRUE(tls_trust::readCertificateNames(root.data(), root.size(), names));
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  ASSERT_TRUE(tls_trust::findRoot(tls_trust::bundle(), names.issuer, names.issuerLength, &key, &keyLength));
  EXPECT_EQ(keyLength, 294u);  // RSA 2048 SubjectPublicKeyInfo
  std::vector<uint8_t> other(names.issuer, names.issuer + names.issuerLength);
  other.back() ^= 1;
  EXPECT_FALSE(tls_trust::findRoot(tls_trust::bundle(), other.data(), other.size(), &key, &keyLength));
  EXPECT_FALSE(tls_trust::findRoot(tls_trust::bundle(), names.issuer, names.issuerLength - 1, &key, &keyLength));
}

TEST_F(TlsTrust, RejectsAMalformedBundle) {
  const auto root = fixture("rsa_root.der");
  tls_trust::CertificateNames names;
  ASSERT_TRUE(tls_trust::readCertificateNames(root.data(), root.size(), names));
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  for (const size_t cut : {size_t{0}, size_t{3}, size_t{9}, bundle.size() - 1}) {
    EXPECT_FALSE(tls_trust::findRoot({bundle.data(), cut}, names.issuer, names.issuerLength, &key, &keyLength)) << cut;
  }
}

TEST_F(TlsTrust, ReadsNamesAndTheAuthorityKeyId) {
  const auto intermediate = fixture("odd_intermediate.der");
  tls_trust::CertificateNames names;
  ASSERT_TRUE(tls_trust::readCertificateNames(intermediate.data(), intermediate.size(), names));
  ASSERT_EQ(names.authorityKeyIdLength, 20u);
  for (size_t i = 0; i < 20; ++i) EXPECT_EQ(names.authorityKeyId[i], i + 1);
  EXPECT_NE(names.subjectLength, names.issuerLength);
  const auto plain = fixture("intermediate.der");
  ASSERT_TRUE(tls_trust::readCertificateNames(plain.data(), plain.size(), names));
  EXPECT_EQ(names.authorityKeyIdLength, 0u);
  std::vector<uint8_t> cut(plain.begin(), plain.end() - 1);
  EXPECT_FALSE(tls_trust::readCertificateNames(cut.data(), cut.size(), names));
}

// The anchor of a bundle root is a CA certificate wolfSSL accepts as a root, with the bundle's
// Name and key.
TEST_F(TlsTrust, BuildsAnAnchorWolfSslLoads) {
  const auto root = fixture("rsa_root.der");
  tls_trust::CertificateNames names;
  ASSERT_TRUE(tls_trust::readCertificateNames(root.data(), root.size(), names));
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  ASSERT_TRUE(tls_trust::findRoot(tls_trust::bundle(), names.subject, names.subjectLength, &key, &keyLength));
  const uint8_t keyId[20] = {7};
  const size_t size = tls_trust::buildAnchor(names.subject, names.subjectLength, key, keyLength, keyId, 20, nullptr, 0);
  ASSERT_GT(size, keyLength + 2 * names.subjectLength);
  std::vector<uint8_t> anchor(size);
  EXPECT_EQ(
      tls_trust::buildAnchor(names.subject, names.subjectLength, key, keyLength, keyId, 20, anchor.data(), size - 1),
      size);  // too small: nothing written
  EXPECT_EQ(anchor[0], 0);
  ASSERT_EQ(tls_trust::buildAnchor(names.subject, names.subjectLength, key, keyLength, keyId, 20, anchor.data(), size),
            size);
  tls_trust::CertificateNames anchorNames;
  ASSERT_TRUE(tls_trust::readCertificateNames(anchor.data(), anchor.size(), anchorNames));
  EXPECT_EQ(std::vector<uint8_t>(anchorNames.subject, anchorNames.subject + anchorNames.subjectLength),
            std::vector<uint8_t>(names.subject, names.subject + names.subjectLength));
  WOLFSSL_CTX* ctx = wolfSSL_CTX_new(wolfTLSv1_3_client_method());
  EXPECT_EQ(wolfSSL_CTX_load_verify_buffer(ctx, anchor.data(), static_cast<long>(size), WOLFSSL_FILETYPE_ASN1),
            WOLFSSL_SUCCESS);
  wolfSSL_CTX_free(ctx);
  // A key that is neither RSA nor ECC.
  std::vector<uint8_t> otherKey(key, key + keyLength);
  otherKey[6] ^= 1;
  EXPECT_EQ(tls_trust::buildAnchor(names.subject, names.subjectLength, otherKey.data(), otherKey.size(), nullptr, 0,
                                   nullptr, 0),
            0u);
}

TEST_F(TlsTrust, AcceptsAChainUnderARsaBundleRootAfterOneRetry) {
  const Result first = handshake({"leaf_via_intermediate", "intermediate"}, "books.test");
  EXPECT_TRUE(first.connected);
  EXPECT_EQ(first.attempts, 2);
  // The root is now known: no retry for the next connection.
  const Result second = handshake({"leaf_via_intermediate", "intermediate"}, "books.test");
  EXPECT_TRUE(second.connected);
  EXPECT_EQ(second.attempts, 1);
}

TEST_F(TlsTrust, AcceptsALeafSignedDirectlyByAnEccBundleRoot) {
  EXPECT_TRUE(handshake({"leaf_from_ecc_root"}, "ecc.test").connected);
}

TEST_F(TlsTrust, KeepsLearnedRootsAcrossARestore) {
  ASSERT_TRUE(handshake({"leaf_from_ecc_root"}, "ecc.test").connected);
  tls_trust::LearnedRoot saved[tls_trust::kMaxLearned];
  const size_t count = tls_trust::learnedRoots(saved, tls_trust::kMaxLearned);
  ASSERT_EQ(count, 1u);
  tls_trust::forgetLearnedRoots();
  tls_trust::restoreLearnedRoots(saved, count);
  const Result again = handshake({"leaf_from_ecc_root"}, "ecc.test");
  EXPECT_TRUE(again.connected);
  EXPECT_EQ(again.attempts, 1);
}

// The record lives in RTC memory, which holds anything after a power cut.
TEST_F(TlsTrust, RestoresLearnedRootsOnlyFromAnIntactRecord) {
  ASSERT_TRUE(handshake({"leaf_from_ecc_root"}, "ecc.test").connected);
  ASSERT_TRUE(handshake({"leaf_via_odd", "odd_intermediate"}, "odd.test").connected);
  tls_trust::LearnedRootsRecord record;
  tls_trust::saveLearnedRoots(record);
  ASSERT_EQ(record.count, 2u);

  tls_trust::forgetLearnedRoots();
  EXPECT_TRUE(tls_trust::restoreLearnedRoots(record));
  tls_trust::LearnedRoot roots[tls_trust::kMaxLearned];
  EXPECT_EQ(tls_trust::learnedRoots(roots, tls_trust::kMaxLearned), 2u);
  EXPECT_EQ(handshake({"leaf_via_odd", "odd_intermediate"}, "odd.test").attempts, 1);

  // Any changed byte: nothing is restored, and what was learned is forgotten.
  for (size_t at = 0; at < offsetof(tls_trust::LearnedRootsRecord, crc) + 4; at += 7) {
    tls_trust::LearnedRootsRecord damaged = record;
    reinterpret_cast<uint8_t*>(&damaged)[at] ^= 0x10;
    EXPECT_FALSE(tls_trust::restoreLearnedRoots(damaged)) << at;
    EXPECT_EQ(tls_trust::learnedRoots(roots, tls_trust::kMaxLearned), 0u) << at;
    ASSERT_TRUE(tls_trust::restoreLearnedRoots(record));
  }
  // A consistent record (CRC recomputed) that holds impossible values is refused too.
  for (const bool longKeyId : {false, true}) {
    tls_trust::LearnedRootsRecord forged = record;
    if (longKeyId) {
      forged.roots[1].keyIdLength = tls_trust::kMaxKeyId + 1;
    } else {
      forged.count = tls_trust::kMaxLearned + 1;
    }
    // Recompute the CRC over the forged bytes as saveLearnedRoots() does.
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < offsetof(tls_trust::LearnedRootsRecord, crc); ++i) {
      crc ^= reinterpret_cast<const uint8_t*>(&forged)[i];
      for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    forged.crc = ~crc;
    EXPECT_FALSE(tls_trust::restoreLearnedRoots(forged)) << longKeyId;
    EXPECT_EQ(tls_trust::learnedRoots(roots, tls_trust::kMaxLearned), 0u);
  }
  // Uninitialised memory (all zeros, all ones).
  for (const uint8_t fill : {uint8_t{0}, uint8_t{0xFF}}) {
    tls_trust::LearnedRootsRecord junk;
    memset(&junk, fill, sizeof(junk));
    EXPECT_FALSE(tls_trust::restoreLearnedRoots(junk));
  }
}

TEST_F(TlsTrust, RejectsAnotherHostName) {
  EXPECT_FALSE(handshake({"leaf_via_intermediate", "intermediate"}, "other.test").connected);
  EXPECT_FALSE(handshake({"leaf_from_ecc_root"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsAnExpiredLeafOrIntermediate) {
  EXPECT_FALSE(handshake({"leaf_expired", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_old_intermediate", "old_intermediate"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsARootOutsideTheBundleUnlessLoadedFromTheCard) {
  const Result outside = handshake({"leaf_from_stray_root"}, "books.test");
  EXPECT_FALSE(outside.connected);
  EXPECT_EQ(outside.attempts, 1);  // nothing to learn
  EXPECT_TRUE(handshake({"leaf_from_stray_root"}, "books.test", "stray_root").connected);
}

TEST_F(TlsTrust, AcceptsAnIntermediateUnderARootFromTheCard) {
  EXPECT_FALSE(handshake({"leaf_via_stray_intermediate", "stray_intermediate"}, "books.test").connected);
  EXPECT_TRUE(handshake({"leaf_via_stray_intermediate", "stray_intermediate"}, "books.test", "stray_root").connected);
}

TEST_F(TlsTrust, RejectsALeafThatOnlyNamesTheRealIntermediate) {
  EXPECT_TRUE(handshake({"leaf_via_intermediate", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"forged_leaf", "intermediate"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsAnIntermediateThatOnlyNamesABundleRoot) {
  const Result forged = handshake({"leaf_via_intermediate", "forged_intermediate"}, "books.test");
  EXPECT_FALSE(forged.connected);
  EXPECT_EQ(forged.attempts, 2);  // the root is learned, the signature still fails
  EXPECT_FALSE(handshake({"leaf_via_intermediate", "forged_intermediate"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsEverythingWithAnEmptyBundle) {
  tls_trust::setBundle({});
  EXPECT_FALSE(handshake({"leaf_via_intermediate", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_from_ecc_root"}, "ecc.test").connected);
}

TEST_F(TlsTrust, RejectsACertificateIssuedByAServerCertificate) {
  EXPECT_FALSE(handshake({"signed_by_leaf", "leaf_via_intermediate", "intermediate"}, "evil.test").connected);
}

// TLS-1 (meta-rapport 18): wolfSSL's own checks apply once the anchor is loaded.
TEST_F(TlsTrust, RejectsAnIntermediateWithoutCertificateSigningUsage) {
  EXPECT_FALSE(handshake({"leaf_via_no_certsign", "intermediate_no_certsign"}, "books.test").connected);
}

TEST_F(TlsTrust, EnforcesTheIntermediatePathLength) {
  EXPECT_TRUE(handshake({"leaf_via_sub1", "sub_intermediate1", "intermediate_pathlen1"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_sub0", "sub_intermediate0", "intermediate_pathlen0"}, "books.test").connected);
}

TEST_F(TlsTrust, RequiresServerAuthenticationWhenTheLeafNamesAnExtendedKeyUsage) {
  EXPECT_TRUE(handshake({"leaf_server_auth", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_client_auth", "intermediate"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsAnIntermediateLimitedToCodeSigning) {
  EXPECT_FALSE(handshake({"leaf_via_code_signing", "intermediate_code_signing"}, "books.test").connected);
  EXPECT_TRUE(handshake({"leaf_via_any_usage", "intermediate_any_usage"}, "books.test").connected);
}

TEST_F(TlsTrust, RejectsAnUnknownCriticalExtension) {
  EXPECT_TRUE(handshake({"leaf_unknown_noncritical", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_unknown_critical", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_unknown_critical", "intermediate_unknown_critical"}, "books.test").connected);
}

TEST_F(TlsTrust, RefusesASha1Signature) {
  EXPECT_FALSE(handshake({"leaf_sha1", "intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_sha1_intermediate", "intermediate_sha1"}, "books.test").connected);
}

// The trust comes from the bundle, not from the root's own signature.
TEST_F(TlsTrust, AcceptsABundleRootSentSelfSignedWithSha1) {
  EXPECT_TRUE(handshake({"leaf_from_ecc_root", "ecc_root_sha1"}, "ecc.test").connected);
}

TEST_F(TlsTrust, FindsARootByTheKeyIdentifierItsIntermediateNames) {
  EXPECT_TRUE(handshake({"leaf_via_odd", "odd_intermediate"}, "odd.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_odd", "odd_intermediate_forged"}, "odd.test").connected);
}

TEST_F(TlsTrust, AcceptsABundleRootSentCrossSignedByAnUnknownRoot) {
  EXPECT_TRUE(handshake({"leaf_via_intermediate", "intermediate", "rsa_root_cross_signed"}, "books.test").connected);
}

TEST_F(TlsTrust, RetriesAtMostOncePerRoot) {
  for (int i = 0; i < 3; ++i) {
    const Result forged = handshake({"leaf_via_intermediate", "forged_intermediate"}, "books.test");
    EXPECT_FALSE(forged.connected);
    EXPECT_EQ(forged.attempts, i == 0 ? 2 : 1) << i;
  }
  // A root whose anchor cannot be built keeps missing: one retry, then none.
  for (int i = 0; i < 3; ++i) {
    const Result broken = handshake({"leaf_from_broken_root"}, "books.test");
    EXPECT_FALSE(broken.connected);
    EXPECT_EQ(broken.attempts, i == 0 ? 2 : 1) << i;
  }
}

}  // namespace
