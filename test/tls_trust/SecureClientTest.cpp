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

#include <cstdio>
#include <cstdlib>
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

TEST_F(SecureClientTrust, MatchesAServerReachedByItsIpAddress) {
  serve({"leaf_ip", "intermediate"});
  const Outcome first = connect("192.168.1.20");
  EXPECT_TRUE(first.connected) << first.error;
  const Outcome other = connect("192.168.1.21");
  EXPECT_FALSE(other.connected);
  EXPECT_TRUE(freeink::SecureClient::isCertificateError(other.error)) << other.error;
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

// --- Memory (beta.3 TLS-6) --------------------------------------------------------------
#ifndef SECURE_CLIENT_TEST_SYSTEM_WOLFSSL
// Measured on the device's wolfSSL only: the system library (SecureClientHostTest) frees some
// blocks, such as the random generator's in wc_FreeRng, with free() instead of its allocator
// hooks, so counting hooks swapped in for one connect() would free foreign blocks.

// Peak of wolfSSL's heap during one connect(), counted through wolfSSL's allocator hooks.
// The host is 64-bit: pointers and size fields are twice the device's, so these figures are
// an upper bound of the device's; they say how the trust scales, not the exact device peak.

struct HeapCount {
  size_t current = 0;
  size_t peak = 0;
};
HeapCount g_heap;

void* countingMalloc(size_t size) {
  auto* block = static_cast<size_t*>(malloc(size + sizeof(size_t) * 2));
  if (!block) return nullptr;
  block[0] = size;
  g_heap.current += size;
  if (g_heap.current > g_heap.peak) g_heap.peak = g_heap.current;
  return block + 2;
}
void countingFree(void* pointer) {
  if (!pointer) return;
  auto* block = static_cast<size_t*>(pointer) - 2;
  g_heap.current -= block[0];
  free(block);
}
void* countingRealloc(void* pointer, size_t size) {
  void* fresh = countingMalloc(size);
  if (fresh && pointer) {
    const size_t old = (static_cast<size_t*>(pointer) - 2)[0];
    memcpy(fresh, pointer, old < size ? old : size);
  }
  countingFree(pointer);
  return fresh;
}

size_t connectPeak(const char* host, bool* connected) {
  wolfSSL_SetAllocators(countingMalloc, countingFree, countingRealloc);
  g_heap = {};
  g_server.connections = 0;
  {
    freeink::SecureClient client;
    *connected = client.connect(host, 443) == 1;
    client.stop();
  }
  // The test server's session is counted too: subtract a server-only run's peak? Simpler:
  // both runs below share it, so the differences are the client's.
  wolfSSL_SetAllocators(nullptr, nullptr, nullptr);
  return g_heap.peak;
}

TEST_F(SecureClientTrust, MeasuresTheMemoryOfTheTrustInAConnection) {
  serve({"leaf_from_ecc_root"});
  bool connected = false;
  ASSERT_TRUE(connect("ecc.test").connected);  // learns the ECC root
  const size_t learned = connectPeak("ecc.test", &connected);
  ASSERT_TRUE(connected);

  // Two more learned roots (RSA and the odd key id), then the same ECC connection again.
  serve({"leaf_via_intermediate", "intermediate"});
  ASSERT_TRUE(connect("books.test").connected);
  serve({"leaf_via_odd", "odd_intermediate"});
  ASSERT_TRUE(connect("odd.test").connected);
  serve({"leaf_from_ecc_root"});
  const size_t threeLearned = connectPeak("ecc.test", &connected);
  ASSERT_TRUE(connected);
  const size_t perAnchor = (threeLearned - learned) / 2;

  // The same connection with SD card roots: distinct CA certificates of the fixtures.
  const char* roots[] = {"rsa_root",     "stray_root",         "odd_root",         "selfsigned_ca",   "selfsigned_leaf",
                         "intermediate", "stray_intermediate", "odd_intermediate", "old_intermediate"};
  size_t kept = 0;
  size_t bytes = 0;
  for (const char* name : roots) {
    const std::string file = pem(fixture(std::string(name) + ".der"));
    kept += tls_trust::addExtraRootFile(reinterpret_cast<const uint8_t*>(file.data()), file.size()).kept;
    bytes += file.size();
  }
  const size_t withCard = connectPeak("ecc.test", &connected);
  ASSERT_TRUE(connected);
  ASSERT_GT(kept, 0u);
  const size_t perRoot = (withCard - threeLearned) / kept;
  std::printf(
      "[TLS-6] peak of one connect (client + test server): %zu B with 1 learned anchor, %zu B with 3 "
      "(%zu B per learned anchor); %zu B with %zu card roots more (%zu B of PEM): %zu B per card root "
      "(64-bit host)\n",
      learned, threeLearned, perAnchor, withCard, kept, bytes, perRoot);
  RecordProperty("peak_learned", static_cast<int>(learned));
  RecordProperty("per_learned_anchor", static_cast<int>(perAnchor));
  RecordProperty("per_card_root", static_cast<int>(perRoot));
  EXPECT_LE(perAnchor * tls_trust::kMaxLearned, 16u * 1024u);
  // The budget of the plan (TLS-6): a full card folder (kMaxExtraRoots) adds at most 48 KB
  // to a connection on this host, so well under that on the 32-bit device.
  EXPECT_LE(perRoot * tls_trust::kMaxExtraRoots, 48u * 1024u);
}
#endif  // SECURE_CLIENT_TEST_SYSTEM_WOLFSSL

}  // namespace
