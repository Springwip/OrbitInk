// TlsTrust (beta.3 n° 2): real wolfSSL handshakes in memory between a test server and a
// client that has no root certificate but tls_trust::verifyCallback and a root bundle in
// ESP-IDF's layout (fixtures/make_fixtures.py, under test/tls_trust).
#include <gtest/gtest.h>
#include <wolfssl/ssl.h>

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

struct Result {
  bool connected = false;
  int error = 0;
};

// `chain` is the leaf, then any intermediates, as the server sends them. `extraRoot` is a
// root loaded into the client's context, as one from the SD card would be.
Result handshake(const std::vector<std::string>& chain, const std::string& host, const std::string& extraRoot = "") {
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
  wolfSSL_CTX_set_verify(clientCtx, WOLFSSL_VERIFY_PEER, tls_trust::verifyCallback);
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
  wolfSSL_UseSNI(client, WOLFSSL_SNI_HOST_NAME, host.c_str(), static_cast<unsigned short>(host.size()));
  wolfSSL_check_domain_name(client, host.c_str());

  Result result;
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

class TlsTrust : public ::testing::Test {
 protected:
  void SetUp() override {
    bundle = fixture("bundle.bin");
    tls_trust::setBundle({bundle.data(), bundle.size()});
  }
  void TearDown() override { tls_trust::setBundle({}); }
  std::vector<uint8_t> bundle;
};

TEST_F(TlsTrust, FindsARootByItsExactSubjectName) {
  const auto root = fixture("rsa_root.der");
  const uint8_t* issuer = nullptr;
  size_t issuerLength = 0;
  ASSERT_TRUE(tls_trust::certificateIssuer(root.data(), root.size(), &issuer, &issuerLength));
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  ASSERT_TRUE(tls_trust::findRoot(tls_trust::bundle(), issuer, issuerLength, &key, &keyLength));
  EXPECT_EQ(keyLength, 294u);  // RSA 2048 SubjectPublicKeyInfo
  std::vector<uint8_t> other(issuer, issuer + issuerLength);
  other.back() ^= 1;
  EXPECT_FALSE(tls_trust::findRoot(tls_trust::bundle(), other.data(), other.size(), &key, &keyLength));
  EXPECT_FALSE(tls_trust::findRoot(tls_trust::bundle(), issuer, issuerLength - 1, &key, &keyLength));
}

TEST_F(TlsTrust, RejectsAMalformedBundle) {
  const auto root = fixture("rsa_root.der");
  const uint8_t* issuer = nullptr;
  size_t issuerLength = 0;
  ASSERT_TRUE(tls_trust::certificateIssuer(root.data(), root.size(), &issuer, &issuerLength));
  const uint8_t* key = nullptr;
  size_t keyLength = 0;
  for (const size_t cut : {size_t{0}, size_t{3}, size_t{9}, bundle.size() - 1}) {
    EXPECT_FALSE(tls_trust::findRoot({bundle.data(), cut}, issuer, issuerLength, &key, &keyLength)) << cut;
  }
}

TEST_F(TlsTrust, AcceptsAChainUnderARsaBundleRoot) {
  EXPECT_TRUE(handshake({"leaf_via_intermediate", "intermediate"}, "books.test").connected);
}

TEST_F(TlsTrust, AcceptsALeafSignedDirectlyByAnEccBundleRoot) {
  EXPECT_TRUE(handshake({"leaf_from_ecc_root"}, "ecc.test").connected);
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
  EXPECT_FALSE(handshake({"leaf_from_stray_root"}, "books.test").connected);
  EXPECT_TRUE(handshake({"leaf_from_stray_root"}, "books.test", "stray_root").connected);
}

TEST_F(TlsTrust, RejectsAnIntermediateThatOnlyNamesABundleRoot) {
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

TEST_F(TlsTrust, ReadsTheCaFlagAndTheValidityPeriod) {
  tls_trust::CertificateFields fields;
  const auto intermediate = fixture("intermediate.der");
  ASSERT_TRUE(tls_trust::readCertificate(intermediate.data(), intermediate.size(), fields));
  EXPECT_TRUE(fields.isCa);
  EXPECT_EQ(fields.notBefore, 20250101000000ULL);
  EXPECT_EQ(fields.notAfter, 21250101000000ULL);
  const auto leaf = fixture("leaf_via_intermediate.der");
  ASSERT_TRUE(tls_trust::readCertificate(leaf.data(), leaf.size(), fields));
  EXPECT_FALSE(fields.isCa);
  const auto old = fixture("leaf_expired.der");
  ASSERT_TRUE(tls_trust::readCertificate(old.data(), old.size(), fields));
  EXPECT_EQ(fields.notAfter, 20010101000000ULL);
  std::vector<uint8_t> cut(leaf.begin(), leaf.end() - 1);
  EXPECT_FALSE(tls_trust::readCertificate(cut.data(), cut.size(), fields));
}

TEST_F(TlsTrust, ChainNeedsAKnownClock) {
  const auto leaf = fixture("leaf_via_intermediate.der");
  const auto intermediate = fixture("intermediate.der");
  const tls_trust::ChainCertificate chain[] = {{leaf.data(), leaf.size()}, {intermediate.data(), intermediate.size()}};
  EXPECT_TRUE(tls_trust::chainEndsAtBundleRoot(tls_trust::bundle(), chain, 2, 0, 20261216120000ULL));
  EXPECT_FALSE(tls_trust::chainEndsAtBundleRoot(tls_trust::bundle(), chain, 2, 0, 0));
  EXPECT_FALSE(tls_trust::chainEndsAtBundleRoot(tls_trust::bundle(), chain, 2, 0, 21260101000000ULL));
  EXPECT_FALSE(tls_trust::chainEndsAtBundleRoot(tls_trust::bundle(), chain, 1, 0, 20261216120000ULL));
}

}  // namespace
