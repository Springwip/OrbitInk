// The https connections as the firmware makes them: the pinned SDK's SecureClient with
// patches/freeink-sdk/0006-default-certificate-trust.patch, tls_trust installed as its default
// trust, and the Mbed TLS release of each device (3.6 on the EEGO A4, 4.1 on the Metalio
// 4 Plus). The TCP transport is a stub (stubs/) that talks to an OpenSSL server in memory, with
// the certificates of fixtures/ (make_fixtures.py) and a root bundle in ESP-IDF's layout.
#include <SecureClient.h>
#include <gtest/gtest.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <psa/crypto.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "TestCertificates.h"
#include "TlsTrust.h"

namespace {

using test_certificates::fixture;
using test_certificates::pem;

// The test server: one context with the chain under test, one session per TCP connect.
struct Server {
  SSL_CTX* ctx = nullptr;
  int connections = 0;
};
Server g_server;

}  // namespace

struct TestTlsSession {
  SSL* ssl = nullptr;
  std::string toClient;
};

namespace {

void pump(TestTlsSession& session) {
  char buffer[4096];
  // Handshake first, then every byte received is sent back.
  if (SSL_do_handshake(session.ssl) == 1) {
    int n = 0;
    while ((n = SSL_read(session.ssl, buffer, sizeof(buffer))) > 0) SSL_write(session.ssl, buffer, n);
  }
  ERR_clear_error();
  int n = 0;
  while ((n = BIO_read(SSL_get_wbio(session.ssl), buffer, sizeof(buffer))) > 0) session.toClient.append(buffer, n);
}

}  // namespace

TestTlsSession* testTlsOpen(const char*) {
  if (g_server.ctx == nullptr) return nullptr;
  ++g_server.connections;
  auto* session = new TestTlsSession;
  session->ssl = SSL_new(g_server.ctx);
  SSL_set_bio(session->ssl, BIO_new(BIO_s_mem()), BIO_new(BIO_s_mem()));
  SSL_set_accept_state(session->ssl);
  return session;
}

void testTlsClose(TestTlsSession* session) {
  SSL_free(session->ssl);
  delete session;
}

void testTlsClientWrites(TestTlsSession* session, const uint8_t* data, const size_t size) {
  BIO_write(SSL_get_rbio(session->ssl), data, static_cast<int>(size));
  pump(*session);
}

std::string& testTlsToClient(TestTlsSession* session) { return session->toClient; }

namespace {

tls_trust::ExtraRootFile addRootFile(const std::string& bytes) {
  return tls_trust::addExtraRootFile(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
}

std::string derFile(const std::string& name) {
  const auto der = fixture(name + ".der");
  return {der.begin(), der.end()};
}

std::string pemFile(const std::string& name) { return pem(fixture(name + ".der")); }

// Cut inside the base64 and without its END line, as a copy interrupted half way would.
std::string truncated(const std::string& pemText) { return pemText.substr(0, pemText.size() / 2) + "\n"; }

// A server that gives up on a ClientHello offering TLS 1.3.
int refuseTls13Offer(SSL* ssl, int* alert, void*) {
  const unsigned char* versions = nullptr;
  size_t length = 0;
  if (SSL_client_hello_get0_ext(ssl, TLSEXT_TYPE_supported_versions, &versions, &length) != 1) return 1;
  for (size_t i = 1; i + 1 < length; i += 2) {
    if (versions[i] == 0x03 && versions[i + 1] == 0x04) {
      *alert = SSL_AD_PROTOCOL_VERSION;
      return SSL_CLIENT_HELLO_ERROR;
    }
  }
  return 1;
}

struct Certificate {
  explicit Certificate(const std::string& name) {
    mbedtls_x509_crt_init(&crt);
    const auto der = fixture(name + ".der");
    parsed = psa_crypto_init() == PSA_SUCCESS && mbedtls_x509_crt_parse_der(&crt, der.data(), der.size()) == 0;
  }
  ~Certificate() { mbedtls_x509_crt_free(&crt); }
  mbedtls_x509_crt crt;
  bool parsed = false;
};

struct Outcome {
  bool connected = false;
  int connections = 0;
  int error = 0;
  uint32_t refusal = 0;
};

class TlsTrust : public ::testing::Test {
 protected:
  void SetUp() override {
    bundle = fixture("bundle.bin");
    tls_trust::setBundle({bundle.data(), bundle.size()});
    tls_trust::forgetExtraRoots();
    freeink::SecureClient::DefaultTrust trust{};
    trust.trustedCa = tls_trust::trustedCa;
    trust.verify = tls_trust::verifyCertificate;
    freeink::SecureClient::setDefaultTrust(trust);
  }
  void TearDown() override {
    SSL_CTX_free(g_server.ctx);
    g_server = {};
    freeink::SecureClient::setDefaultTrust({});
    tls_trust::forgetExtraRoots();
    tls_trust::setBundle({});
  }

  // The server presents `chain` (leaf first) with the leaf's key.
  static void serve(const std::vector<std::string>& chain) {
    SSL_CTX_free(g_server.ctx);
    g_server = {};
    g_server.ctx = SSL_CTX_new(TLS_server_method());
    SSL_CTX_set_security_level(g_server.ctx, 0);  // the refusals tested are the client's
    for (size_t i = 0; i < chain.size(); ++i) {
      const auto der = fixture(chain[i] + ".der");
      const unsigned char* at = der.data();
      X509* certificate = d2i_X509(nullptr, &at, static_cast<long>(der.size()));
      ASSERT_NE(certificate, nullptr) << chain[i];
      if (i == 0) {
        ASSERT_EQ(SSL_CTX_use_certificate(g_server.ctx, certificate), 1);
        X509_free(certificate);
      } else {
        ASSERT_EQ(SSL_CTX_add_extra_chain_cert(g_server.ctx, certificate), 1);
      }
    }
    const auto der = fixture(chain[0] + ".key.der");
    const unsigned char* at = der.data();
    EVP_PKEY* key = d2i_AutoPrivateKey(nullptr, &at, static_cast<long>(der.size()));
    ASSERT_EQ(SSL_CTX_use_PrivateKey(g_server.ctx, key), 1);
    EVP_PKEY_free(key);
  }

  static Outcome connect(const std::string& host) {
    g_server.connections = 0;
    freeink::SecureClient client;
    Outcome outcome;
    outcome.connected = client.connect(host.c_str(), 443) == 1;
    outcome.connections = g_server.connections;
    outcome.error = client.lastError();
    outcome.refusal = freeink::SecureClient::lastCertificateRefusal();
    return outcome;
  }

  // `extraRoot` replaces the SD card roots with that one certificate, as a PEM file.
  static Outcome handshake(const std::vector<std::string>& chain, const std::string& host,
                           const std::string& extraRoot = "") {
    if (!extraRoot.empty()) {
      tls_trust::forgetExtraRoots();
      EXPECT_EQ(addRootFile(pemFile(extraRoot)).kept, 1);
    }
    serve(chain);
    return connect(host);
  }

  // Refused because of the certificate, in one attempt, for (at least) `flag`.
  static void expectRefused(const Outcome& outcome, const uint32_t flag, const int connections = 1) {
    EXPECT_FALSE(outcome.connected);
    EXPECT_EQ(outcome.connections, connections);
    EXPECT_NE(outcome.error, 0);
    EXPECT_EQ(outcome.refusal & flag, flag) << std::hex << outcome.refusal;
  }

  std::vector<uint8_t> bundle;
};

// --- The root bundle -----------------------------------------------------------------------

TEST_F(TlsTrust, FindsARootByItsExactSubjectName) {
  const Certificate root("rsa_root");
  ASSERT_TRUE(root.parsed);
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  const tls_trust::RootBundle roots{bundle.data(), bundle.size()};
  const auto& name = root.crt.subject_raw;
  ASSERT_TRUE(tls_trust::findRoot(roots, name.p, name.len, &key, &keyLength));
  EXPECT_EQ(std::vector<uint8_t>(key, key + keyLength),
            std::vector<uint8_t>(root.crt.pk_raw.p, root.crt.pk_raw.p + root.crt.pk_raw.len));
  std::vector<uint8_t> other(name.p, name.p + name.len);
  other.back() ^= 1;
  EXPECT_FALSE(tls_trust::findRoot(roots, other.data(), other.size(), &key, &keyLength));
  EXPECT_FALSE(tls_trust::findRoot(roots, name.p, name.len - 1, &key, &keyLength));
}

TEST_F(TlsTrust, RejectsAMalformedBundle) {
  const Certificate root("rsa_root");
  ASSERT_TRUE(root.parsed);
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  for (const size_t cut : {size_t{0}, size_t{3}, size_t{9}, bundle.size() - 1}) {
    EXPECT_FALSE(
        tls_trust::findRoot({bundle.data(), cut}, root.crt.subject_raw.p, root.crt.subject_raw.len, &key, &keyLength))
        << cut;
  }
}

TEST_F(TlsTrust, AcceptsAChainUnderABundleRootInOneConnection) {
  const Outcome rsa = handshake({"leaf_via_intermediate", "intermediate"}, "books.test");
  EXPECT_TRUE(rsa.connected) << rsa.error;
  EXPECT_EQ(rsa.connections, 1);
  EXPECT_EQ(rsa.refusal, 0u);
  const Outcome ecc = handshake({"leaf_from_ecc_root"}, "ecc.test");
  EXPECT_TRUE(ecc.connected) << ecc.error;
  EXPECT_EQ(ecc.connections, 1);
}

TEST_F(TlsTrust, RejectsEverythingWithAnEmptyBundle) {
  tls_trust::setBundle({});
  expectRefused(handshake({"leaf_via_intermediate", "intermediate"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  expectRefused(handshake({"leaf_from_ecc_root"}, "ecc.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
}

TEST_F(TlsTrust, RefusesABundleRootWithADamagedKey) {
  expectRefused(handshake({"leaf_from_broken_root"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
}

// The trust comes from the bundle, not from the root's own signature.
TEST_F(TlsTrust, AcceptsABundleRootSentSelfSignedWithSha1) {
  EXPECT_TRUE(handshake({"leaf_from_ecc_root", "ecc_root_sha1"}, "ecc.test").connected);
}

TEST_F(TlsTrust, AcceptsABundleRootSentCrossSignedByAnUnknownRoot) {
  EXPECT_TRUE(handshake({"leaf_via_intermediate", "intermediate", "rsa_root_cross_signed"}, "books.test").connected);
}

TEST_F(TlsTrust, AcceptsARootWhoseIntermediateNamesAnUnusualKeyIdentifier) {
  EXPECT_TRUE(handshake({"leaf_via_odd", "odd_intermediate"}, "odd.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_odd", "odd_intermediate_forged"}, "odd.test").connected);
}

// --- What a chain must satisfy -------------------------------------------------------------

TEST_F(TlsTrust, RejectsAnotherHostName) {
  expectRefused(handshake({"leaf_via_intermediate", "intermediate"}, "other.test"), MBEDTLS_X509_BADCERT_CN_MISMATCH);
  expectRefused(handshake({"leaf_from_ecc_root"}, "books.test"), MBEDTLS_X509_BADCERT_CN_MISMATCH);
}

TEST_F(TlsTrust, MatchesAServerReachedByItsIpAddress) {
  EXPECT_TRUE(handshake({"leaf_ip", "intermediate"}, "192.168.1.20").connected);
  expectRefused(handshake({"leaf_ip", "intermediate"}, "192.168.1.21"), MBEDTLS_X509_BADCERT_CN_MISMATCH);
  expectRefused(handshake({"leaf_via_intermediate", "intermediate"}, "192.168.1.20"), MBEDTLS_X509_BADCERT_CN_MISMATCH);
}

TEST_F(TlsTrust, RejectsAnExpiredLeafOrIntermediate) {
  expectRefused(handshake({"leaf_expired", "intermediate"}, "books.test"), MBEDTLS_X509_BADCERT_EXPIRED);
  expectRefused(handshake({"leaf_via_old_intermediate", "old_intermediate"}, "books.test"),
                MBEDTLS_X509_BADCERT_EXPIRED);
}

TEST_F(TlsTrust, RejectsForgedSignatures) {
  expectRefused(handshake({"forged_leaf", "intermediate"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  expectRefused(handshake({"leaf_via_intermediate", "forged_intermediate"}, "books.test"),
                MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  expectRefused(handshake({"leaf_via_p384", "p384_forged_intermediate"}, "p384.test", "p384_root"),
                MBEDTLS_X509_BADCERT_NOT_TRUSTED);
}

TEST_F(TlsTrust, RejectsACertificateIssuedByAServerCertificate) {
  EXPECT_FALSE(handshake({"signed_by_leaf", "leaf_via_intermediate", "intermediate"}, "evil.test").connected);
}

TEST_F(TlsTrust, RejectsAnIntermediateWithoutCertificateSigningUsage) {
  EXPECT_FALSE(handshake({"leaf_via_no_certsign", "intermediate_no_certsign"}, "books.test").connected);
}

TEST_F(TlsTrust, EnforcesTheIntermediatePathLength) {
  EXPECT_TRUE(handshake({"leaf_via_sub1", "sub_intermediate1", "intermediate_pathlen1"}, "books.test").connected);
  EXPECT_FALSE(handshake({"leaf_via_sub0", "sub_intermediate0", "intermediate_pathlen0"}, "books.test").connected);
}

TEST_F(TlsTrust, RequiresServerAuthenticationWhenTheLeafNamesAnExtendedKeyUsage) {
  EXPECT_TRUE(handshake({"leaf_server_auth", "intermediate"}, "books.test").connected);
  expectRefused(handshake({"leaf_client_auth", "intermediate"}, "books.test"), MBEDTLS_X509_BADCERT_EXT_KEY_USAGE);
}

TEST_F(TlsTrust, RejectsAnIntermediateLimitedToCodeSigning) {
  expectRefused(handshake({"leaf_via_code_signing", "intermediate_code_signing"}, "books.test"),
                MBEDTLS_X509_BADCERT_EXT_KEY_USAGE);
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

// --- Roots from the SD card (/.orbitink/certs/) --------------------------------------------

TEST_F(TlsTrust, RejectsARootOutsideTheBundleUnlessLoadedFromTheCard) {
  expectRefused(handshake({"leaf_from_stray_root"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  EXPECT_TRUE(handshake({"leaf_from_stray_root"}, "books.test", "stray_root").connected);
  tls_trust::forgetExtraRoots();
  EXPECT_FALSE(handshake({"leaf_via_stray_intermediate", "stray_intermediate"}, "books.test").connected);
  EXPECT_TRUE(handshake({"leaf_via_stray_intermediate", "stray_intermediate"}, "books.test", "stray_root").connected);
}

TEST_F(TlsTrust, TrustsASelfSignedServerCertificateFromTheCard) {
  expectRefused(handshake({"selfsigned_ca"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  expectRefused(handshake({"selfsigned_leaf"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  // Marked as a CA or not, a self-signed certificate copied to the card is its own anchor.
  EXPECT_TRUE(handshake({"selfsigned_ca"}, "books.test", "selfsigned_ca").connected);
  const Outcome leaf = handshake({"selfsigned_leaf"}, "books.test", "selfsigned_leaf");
  EXPECT_TRUE(leaf.connected) << std::hex << leaf.refusal;
  // It vouches for itself only, under its own name.
  expectRefused(handshake({"selfsigned_leaf"}, "other.test", "selfsigned_leaf"), MBEDTLS_X509_BADCERT_CN_MISMATCH);
  expectRefused(handshake({"selfsigned_ca"}, "books.test", "selfsigned_leaf"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
}

TEST_F(TlsTrust, KeepsACardRootWhateverItsDates) {
  // Its own dates are not checked, those of the server's chain still are.
  EXPECT_TRUE(handshake({"leaf_via_old_intermediate"}, "books.test", "old_intermediate").connected);
  expectRefused(handshake({"leaf_expired", "intermediate"}, "books.test", "rsa_root"), MBEDTLS_X509_BADCERT_EXPIRED);
}

TEST_F(TlsTrust, AcceptsADerRootFile) {
  const tls_trust::ExtraRootFile file = addRootFile(derFile("stray_root"));
  EXPECT_EQ(file.kept, 1);
  EXPECT_EQ(file.refused, 0);
  EXPECT_TRUE(handshake({"leaf_from_stray_root"}, "books.test").connected);
}

TEST_F(TlsTrust, KeepsTheGoodRootFilesWhenOthersAreDamaged) {
  // Files tried before the good one: DER that is not a certificate, a cut PEM, plain text.
  EXPECT_EQ(addRootFile("\x30\x82\x01\x00garbage").refused, 1);
  EXPECT_EQ(addRootFile(truncated(pemFile("selfsigned_leaf"))).refused, 1);
  EXPECT_EQ(addRootFile("not a certificate at all\n").refused, 1);
  EXPECT_EQ(addRootFile(pemFile("stray_root")).kept, 1);
  EXPECT_EQ(tls_trust::extraRoots(), 1u);
  EXPECT_TRUE(handshake({"leaf_from_stray_root"}, "books.test").connected);
}

TEST_F(TlsTrust, KeepsEveryGoodRootOfAFileWithADamagedOne) {
  const tls_trust::ExtraRootFile file =
      addRootFile(pemFile("selfsigned_ca") + truncated(pemFile("selfsigned_leaf")) + pemFile("stray_root"));
  EXPECT_EQ(file.kept, 2);
  EXPECT_EQ(file.refused, 1);
  EXPECT_TRUE(handshake({"selfsigned_ca"}, "books.test").connected);
  EXPECT_TRUE(handshake({"leaf_via_stray_intermediate", "stray_intermediate"}, "books.test").connected);
  EXPECT_FALSE(handshake({"selfsigned_leaf"}, "books.test").connected);
}

TEST_F(TlsTrust, BoundsTheRootFilesKeptFromTheCard) {
  EXPECT_EQ(tls_trust::addExtraRootFile(nullptr, 0).refused, 1);
  EXPECT_TRUE(addRootFile(std::string(tls_trust::kMaxExtraRootFileBytes + 1, 'x')).tooLarge);
  // Files of RSA roots, until the count or the bytes run out: never past either limit.
  const std::string root = pemFile("rsa_root");
  std::string file;
  while (file.size() + root.size() <= tls_trust::kMaxExtraRootFileBytes) file += root;
  int kept = 0;
  for (int i = 0; i < 5; ++i) kept += addRootFile(file).kept;
  EXPECT_EQ(tls_trust::extraRoots(), static_cast<size_t>(kept));
  EXPECT_LE(tls_trust::extraRoots(), tls_trust::kMaxExtraRoots);
  // Small files of one root each stop at kMaxExtraRoots.
  tls_trust::forgetExtraRoots();
  const std::string small = pemFile("ecc_root");
  for (size_t i = 0; i < tls_trust::kMaxExtraRoots; ++i) EXPECT_EQ(addRootFile(small).kept, 1);
  EXPECT_EQ(addRootFile(small).refused, 1);
  EXPECT_EQ(tls_trust::extraRoots(), tls_trust::kMaxExtraRoots);
}

// --- The chain's keys in the logs ----------------------------------------------------------

TEST_F(TlsTrust, NotesTheKeysOfEachVerifiedChain) {
  const uint32_t before = tls_trust::lastChainKeys().serial;
  ASSERT_TRUE(handshake({"leaf_via_intermediate", "intermediate"}, "books.test").connected);
  const tls_trust::ChainKeys chain = tls_trust::lastChainKeys();
  EXPECT_EQ(chain.serial, before + 1);
  EXPECT_EQ(chain.certificates, 2);
  char text[96];
  tls_trust::formatChainKeys(chain, text, sizeof(text));
  EXPECT_STREQ(text, "P-256 ecdsa-sha256 < P-256 rsa-sha256");
  // Cut short, the text still ends inside the buffer.
  char shortText[12];
  tls_trust::formatChainKeys(chain, shortText, sizeof(shortText));
  EXPECT_EQ(strlen(shortText), sizeof(shortText) - 1);
  // A chain shaped like Let's Encrypt's ECDSA one.
  ASSERT_TRUE(handshake({"leaf_via_p384", "p384_intermediate"}, "p384.test", "p384_root").connected);
  tls_trust::formatChainKeys(tls_trust::lastChainKeys(), text, sizeof(text));
  EXPECT_STREQ(text, "P-256 ecdsa-sha384 < P-384 ecdsa-sha384");
}

// --- SecureClient --------------------------------------------------------------------------

TEST_F(TlsTrust, RefusesEverythingWhenNoTrustIsInstalled) {
  freeink::SecureClient::setDefaultTrust({});
  expectRefused(handshake({"leaf_via_intermediate", "intermediate"}, "books.test"), MBEDTLS_X509_BADCERT_NOT_TRUSTED);
  freeink::SecureClient::clearCertificateRefusal();
  EXPECT_EQ(freeink::SecureClient::lastCertificateRefusal(), 0u);
}

TEST_F(TlsTrust, ConnectsToServersLimitedToOneTlsVersion) {
  for (const int version : {TLS1_2_VERSION, TLS1_3_VERSION}) {
    serve({"leaf_via_intermediate", "intermediate"});
    SSL_CTX_set_min_proto_version(g_server.ctx, version);
    SSL_CTX_set_max_proto_version(g_server.ctx, version);
    const Outcome good = connect("books.test");
    EXPECT_TRUE(good.connected) << version << " " << good.error;
    // One version per ClientHello (CVE-2026-115490): TLS 1.2 is a second connection.
    const int connections = version == TLS1_3_VERSION ? 1 : 2;
    EXPECT_EQ(good.connections, connections);
    expectRefused(connect("other.test"), MBEDTLS_X509_BADCERT_CN_MISMATCH, connections);
  }
}

TEST_F(TlsTrust, RetriesWithTls12WhenTheServerGivesUpOnTls13) {
  serve({"leaf_via_intermediate", "intermediate"});
  SSL_CTX_set_client_hello_cb(g_server.ctx, refuseTls13Offer, nullptr);
  const Outcome outcome = connect("books.test");
  EXPECT_TRUE(outcome.connected) << outcome.error;
  EXPECT_EQ(outcome.connections, 2);
}

TEST_F(TlsTrust, RefusesTls11) {
  serve({"leaf_via_intermediate", "intermediate"});
  SSL_CTX_set_max_proto_version(g_server.ctx, TLS1_1_VERSION);
  EXPECT_FALSE(connect("books.test").connected);
}

// More than one record each way, after the session tickets a TLS 1.3 server sends unasked.
TEST_F(TlsTrust, CarriesABodyLargerThanARecordBothWays) {
  for (const int version : {TLS1_2_VERSION, TLS1_3_VERSION}) {
    serve({"leaf_via_intermediate", "intermediate"});
    SSL_CTX_set_max_proto_version(g_server.ctx, version);
    freeink::SecureClient client;
    ASSERT_EQ(client.connect("books.test", 443), 1);
    std::vector<uint8_t> sent(50000);
    for (size_t i = 0; i < sent.size(); ++i) sent[i] = static_cast<uint8_t>(i * 7 + (i >> 8));
    ASSERT_EQ(client.write(sent.data(), sent.size()), sent.size());
    std::vector<uint8_t> received;
    uint8_t buffer[1500];
    for (int idle = 0; received.size() < sent.size() && idle < 100;) {
      const int n = client.available() > 0 ? client.read(buffer, sizeof(buffer)) : 0;
      ASSERT_GE(n, 0);
      if (n == 0) ++idle;
      received.insert(received.end(), buffer, buffer + n);
    }
    EXPECT_EQ(received, sent) << version;
    EXPECT_TRUE(client.connected());
  }
}

TEST_F(TlsTrust, SkipsVerificationOnlyWhenAskedToBeInsecure) {
  serve({"leaf_from_stray_root"});
  freeink::SecureClient client;
  client.setInsecure();
  EXPECT_EQ(client.connect("books.test", 443), 1);
}

}  // namespace
