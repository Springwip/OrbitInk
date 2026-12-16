// The FreeInk SDK's SecureClient as the firmware compiles it: the pinned SDK source with
// patches/freeink-sdk/0006-default-certificate-trust.patch applied (CMake does it at
// configure time), the device's wolfSSL build and tls_trust installed as the default trust,
// as src/network/ServerTrust.cpp installs it. The TCP transport is a stub (secure_client_stubs/)
// that talks to a wolfSSL test server in memory.
#include <SecureClient.h>
#include <gtest/gtest.h>
#include <wolfssl/error-ssl.h>
#include <wolfssl/ssl.h>
#include <wolfssl/wolfcrypt/error-crypt.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "TestCertificates.h"
#include "TlsTrust.h"

namespace {

using test_certificates::fixture;
using test_certificates::pem;

// The test server: one context with the chain under test, one session per TCP connect.
struct Server {
  WOLFSSL_CTX* ctx = nullptr;
  int connections = 0;
};
Server g_server;

}  // namespace

struct TestTlsSession {
  WOLFSSL* ssl = nullptr;
  std::string toServer;
  std::string toClient;
};

namespace {

int serverReceive(WOLFSSL*, char* buffer, int size, void* context) {
  auto* session = static_cast<TestTlsSession*>(context);
  if (session->toServer.empty()) return WOLFSSL_CBIO_ERR_WANT_READ;
  const int n = size < static_cast<int>(session->toServer.size()) ? size : static_cast<int>(session->toServer.size());
  memcpy(buffer, session->toServer.data(), n);
  session->toServer.erase(0, n);
  return n;
}

int serverSend(WOLFSSL*, char* buffer, int size, void* context) {
  static_cast<TestTlsSession*>(context)->toClient.append(buffer, size);
  return size;
}

}  // namespace

TestTlsSession* testTlsOpen(const char*) {
  if (g_server.ctx == nullptr) return nullptr;
  ++g_server.connections;
  auto* session = new TestTlsSession;
  session->ssl = wolfSSL_new(g_server.ctx);
  wolfSSL_SetIOReadCtx(session->ssl, session);
  wolfSSL_SetIOWriteCtx(session->ssl, session);
  return session;
}

void testTlsClose(TestTlsSession* session) {
  wolfSSL_free(session->ssl);
  delete session;
}

void testTlsClientWrites(TestTlsSession* session, const uint8_t* data, const size_t size) {
  session->toServer.append(reinterpret_cast<const char*>(data), size);
  wolfSSL_accept(session->ssl);  // non-blocking: answers what the client has sent so far
}

std::string& testTlsToClient(TestTlsSession* session) { return session->toClient; }

namespace {

// ServerTrust's prepare and learn, around tls_trust.
void prepare(WOLFSSL_CTX* ctx) {
  tls_trust::loadLearnedAnchors(ctx);
  tls_trust::loadExtraRoots(ctx);
}

bool learn(const void* note) {
  tls_trust::MissingRoot missing;
  memcpy(&missing, note, sizeof(missing));
  return tls_trust::learn(missing);
}

class SecureClientTrust : public ::testing::Test {
 protected:
  void SetUp() override {
    wolfSSL_Init();
    bundle = fixture("bundle.bin");
    tls_trust::setBundle({bundle.data(), bundle.size()});
    tls_trust::forgetLearnedRoots();
    tls_trust::forgetExtraRoots();
    installTrust();
  }
  void TearDown() override {
    if (g_server.ctx) wolfSSL_CTX_free(g_server.ctx);
    g_server = {};
    freeink::SecureClient::setDefaultTrust({});
    tls_trust::forgetLearnedRoots();
    tls_trust::forgetExtraRoots();
    tls_trust::setBundle({});
  }

  static void installTrust() {
    freeink::SecureClient::DefaultTrust trust;
    trust.verify = tls_trust::verifyCallback;
    trust.prepare = prepare;
    trust.learn = learn;
    freeink::SecureClient::setDefaultTrust(trust);
  }

  // The server presents `chain` (leaf first) with the leaf's key.
  static void serve(const std::vector<std::string>& chain) {
    if (g_server.ctx) wolfSSL_CTX_free(g_server.ctx);
    g_server = {};
    g_server.ctx = wolfSSL_CTX_new(wolfSSLv23_server_method());
    std::string pemChain;
    for (const auto& name : chain) pemChain += pem(fixture(name + ".der"));
    ASSERT_EQ(
        wolfSSL_CTX_use_certificate_chain_buffer(g_server.ctx, reinterpret_cast<const unsigned char*>(pemChain.data()),
                                                 static_cast<long>(pemChain.size())),
        WOLFSSL_SUCCESS);
    const auto key = fixture(chain[0] + ".key.der");
    ASSERT_EQ(wolfSSL_CTX_use_PrivateKey_buffer(g_server.ctx, key.data(), static_cast<long>(key.size()),
                                                WOLFSSL_FILETYPE_ASN1),
              WOLFSSL_SUCCESS);
    wolfSSL_CTX_SetIORecv(g_server.ctx, serverReceive);
    wolfSSL_CTX_SetIOSend(g_server.ctx, serverSend);
  }

  struct Outcome {
    bool connected;
    int error;
    int connections;
  };
  static Outcome connect(const char* host) {
    g_server.connections = 0;
    freeink::SecureClient client;
    const bool connected = client.connect(host, 443) == 1;
    const Outcome outcome{connected, client.lastError(), g_server.connections};
    client.stop();
    return outcome;
  }

  std::vector<uint8_t> bundle;
};

TEST_F(SecureClientTrust, ConnectsUnderABundleRootAfterExactlyOneRetry) {
  serve({"leaf_via_intermediate", "intermediate"});
  const Outcome first = connect("books.test");
  EXPECT_TRUE(first.connected) << first.error;
  EXPECT_EQ(first.connections, 2);  // no signer, learned the root, one more handshake
  EXPECT_EQ(freeink::SecureClient::lastCertificateRefusal(), 0);
  const Outcome again = connect("books.test");
  EXPECT_TRUE(again.connected) << again.error;
  EXPECT_EQ(again.connections, 1);
}

TEST_F(SecureClientTrust, RefusesAnUnknownAuthorityWithoutRetrying) {
  serve({"leaf_from_stray_root"});
  const Outcome outcome = connect("books.test");
  EXPECT_FALSE(outcome.connected);
  EXPECT_EQ(outcome.error, ASN_NO_SIGNER_E);
  EXPECT_EQ(outcome.connections, 1);  // nothing learned, and no TLS 1.2 attempt
  EXPECT_EQ(freeink::SecureClient::lastCertificateRefusal(), ASN_NO_SIGNER_E);
  freeink::SecureClient::clearCertificateRefusal();
  EXPECT_EQ(freeink::SecureClient::lastCertificateRefusal(), 0);
}

TEST_F(SecureClientTrust, RefusesEverythingWhenNoTrustIsInstalled) {
  freeink::SecureClient::setDefaultTrust({});
  serve({"leaf_via_intermediate", "intermediate"});
  const Outcome outcome = connect("books.test");
  EXPECT_FALSE(outcome.connected);
  EXPECT_EQ(outcome.error, ASN_NO_SIGNER_E);
  EXPECT_EQ(outcome.connections, 1);
}

TEST_F(SecureClientTrust, RefusesAnotherHostName) {
  serve({"leaf_via_intermediate", "intermediate"});
  ASSERT_TRUE(connect("books.test").connected);
  const Outcome outcome = connect("other.test");
  EXPECT_FALSE(outcome.connected);
  EXPECT_EQ(outcome.error, DOMAIN_NAME_MISMATCH);
  EXPECT_EQ(outcome.connections, 1);
  EXPECT_EQ(freeink::SecureClient::lastCertificateRefusal(), DOMAIN_NAME_MISMATCH);
}

TEST_F(SecureClientTrust, RetriesAtMostOnceForARootThatNeverLoads) {
  serve({"leaf_from_broken_root"});
  const Outcome first = connect("books.test");
  EXPECT_FALSE(first.connected);
  EXPECT_EQ(first.connections, 2);  // learned once, still no signer, then stops
  const Outcome again = connect("books.test");
  EXPECT_FALSE(again.connected);
  EXPECT_EQ(again.connections, 1);
}

TEST_F(SecureClientTrust, TrustsARootFromTheCard) {
  const std::string file = pem(fixture("stray_root.der"));
  serve({"leaf_from_stray_root"});
  EXPECT_FALSE(connect("books.test").connected);
  ASSERT_EQ(tls_trust::addExtraRootFile(reinterpret_cast<const uint8_t*>(file.data()), file.size()).kept, 1);
  const Outcome outcome = connect("books.test");
  EXPECT_TRUE(outcome.connected) << outcome.error;
  EXPECT_EQ(outcome.connections, 1);
}

TEST_F(SecureClientTrust, SkipsVerificationOnlyWhenAskedToBeInsecure) {
  serve({"leaf_from_stray_root"});
  g_server.connections = 0;
  freeink::SecureClient client;
  client.setInsecure();
  EXPECT_EQ(client.connect("books.test", 443), 1);
  client.stop();
}

}  // namespace
