#include "ServerTrust.h"

#include <HalStorage.h>
#include <Logging.h>
#include <NetworkErrorHint.h>

#include <cstdio>
#include <ctime>

#ifndef SIMULATOR
#include <SecureClient.h>
#include <TlsTrust.h>
#include <esp_attr.h>
#include <wolfssl/error-ssl.h>
#include <wolfssl/ssl.h>
#include <wolfssl/wolfcrypt/error-crypt.h>

#include <cstring>

// ESP-IDF's root bundle, linked for the OTA (esp_crt_bundle), ~69 KB of names and keys.
extern const uint8_t x509CrtBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t x509CrtBundleEnd[] asm("_binary_x509_crt_bundle_end");
#endif

namespace server_trust {
namespace {

constexpr size_t kMaxRootFileBytes = 16 * 1024;
constexpr size_t kMaxRootsBytes = 32 * 1024;
int s_extraRootCount = 0;

#ifndef SIMULATOR
// The roots learned by past connections survive deep sleep in RTC memory. Raw bytes, so
// that no constructor clears them at boot; tls_trust checks the magic number and the CRC.
RTC_NOINIT_ATTR alignas(4) uint8_t s_learnedRecord[sizeof(tls_trust::LearnedRootsRecord)];
// The PEM text of the SD card roots, read once at boot (a context is made per connection).
std::string s_extraRoots;

void saveLearned() {
  tls_trust::LearnedRootsRecord record;
  tls_trust::saveLearnedRoots(record);
  memcpy(s_learnedRecord, &record, sizeof(record));
}

void prepareContext(WOLFSSL_CTX* ctx) {
  tls_trust::loadLearnedAnchors(ctx);
  if (!s_extraRoots.empty() &&
      wolfSSL_CTX_load_verify_buffer(ctx, reinterpret_cast<const unsigned char*>(s_extraRoots.data()),
                                     static_cast<long>(s_extraRoots.size()), WOLFSSL_FILETYPE_PEM) != WOLFSSL_SUCCESS) {
    LOG_ERR("TLS", "Roots from %s not loaded", ORBITINK_CERTS_DIR);
  }
}

bool learn(const void* note) {
  static_assert(sizeof(tls_trust::MissingRoot) <= freeink::SecureClient::kTrustNoteSize,
                "SecureClient's trust note is too small for tls_trust::MissingRoot");
  tls_trust::MissingRoot missing;
  memcpy(&missing, note, sizeof(missing));
  if (!tls_trust::learn(missing)) return false;
  saveLearned();
  LOG_INF("TLS", "Learned a root of the bundle; connecting again");
  return true;
}

bool endsWith(const char* name, const char* suffix) {
  const size_t length = strlen(name);
  const size_t suffixLength = strlen(suffix);
  return length >= suffixLength && strcasecmp(name + length - suffixLength, suffix) == 0;
}

// Appends the .pem and .crt files of ORBITINK_CERTS_DIR (PEM text) to s_extraRoots.
void readExtraRoots() {
  if (!Storage.exists(ORBITINK_CERTS_DIR)) return;
  HalFile dir = Storage.open(ORBITINK_CERTS_DIR);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return;
  }
  HalFile entry;
  while ((entry = dir.openNextFile())) {
    char name[64];
    entry.getName(name, sizeof(name));
    const size_t size = entry.fileSize();
    if (entry.isDirectory() || (!endsWith(name, ".pem") && !endsWith(name, ".crt"))) {
      entry.close();
      continue;
    }
    if (size == 0 || size > kMaxRootFileBytes || s_extraRoots.size() + size > kMaxRootsBytes) {
      LOG_ERR("TLS", "Skipped %s/%s (%u bytes)", ORBITINK_CERTS_DIR, name, static_cast<unsigned>(size));
      entry.close();
      continue;
    }
    const size_t at = s_extraRoots.size();
    s_extraRoots.resize(at + size + 1);
    const int read = entry.read(&s_extraRoots[at], size);
    entry.close();
    if (read != static_cast<int>(size)) {
      LOG_ERR("TLS", "Cannot read %s/%s", ORBITINK_CERTS_DIR, name);
      s_extraRoots.resize(at);
      continue;
    }
    s_extraRoots[at + size] = '\n';
    for (size_t i = at; i + 27 <= s_extraRoots.size(); ++i) {
      if (memcmp(&s_extraRoots[i], "-----BEGIN CERTIFICATE-----", 27) == 0) ++s_extraRootCount;
    }
    LOG_INF("TLS", "Root file %s/%s read", ORBITINK_CERTS_DIR, name);
  }
  dir.close();
}
#endif

}  // namespace

void begin() {
#ifndef SIMULATOR
  tls_trust::setBundle({x509CrtBundleStart, static_cast<size_t>(x509CrtBundleEnd - x509CrtBundleStart)});
  tls_trust::LearnedRootsRecord record;
  memcpy(&record, s_learnedRecord, sizeof(record));
  // A cold start leaves this memory random: the record is then refused, nothing is learned.
  const bool restored = tls_trust::restoreLearnedRoots(record);
  readExtraRoots();
  freeink::SecureClient::DefaultTrust trust;
  trust.verify = tls_trust::verifyCallback;
  trust.prepare = prepareContext;
  trust.learn = learn;
  freeink::SecureClient::setDefaultTrust(trust);
  network_error_hint::install([] { return refusalMessage(latestRefusal()); });
  LOG_INF("TLS", "Server certificates verified: %s roots kept, %d from the SD card",
          restored ? "learned" : "no learned", s_extraRootCount);
#endif
}

int extraRootCount() { return s_extraRootCount; }

Refusal latestRefusal() {
#ifdef SIMULATOR
  return Refusal::None;
#else
  switch (freeink::SecureClient::lastCertificateRefusal()) {
    case 0:
      return Refusal::None;
    case ASN_NO_SIGNER_E:
    case ASN_SELF_SIGNED_E:
      return Refusal::UnknownAuthority;
    case DOMAIN_NAME_MISMATCH:
    case IPADDR_MISMATCH:
      return Refusal::OtherHost;
    case ASN_AFTER_DATE_E:
    case ASN_BEFORE_DATE_E: {
      // Before 2025 the clock was never set: every certificate looks invalid.
      constexpr time_t kEarliestPlausible = 1735689600;  // 2025-01-01 UTC
      return time(nullptr) < kEarliestPlausible ? Refusal::ClockNotSet : Refusal::Expired;
    }
    default:
      return Refusal::Other;
  }
#endif
}

std::string refusalMessage(const Refusal refusal) {
  switch (refusal) {
    case Refusal::None:
      return {};
    case Refusal::UnknownAuthority: {
      char message[192];
      snprintf(message, sizeof(message), tr(STR_TLS_UNKNOWN_AUTHORITY_FORMAT), ORBITINK_CERTS_DIR);
      return message;
    }
    case Refusal::OtherHost:
      return tr(STR_TLS_OTHER_HOST);
    case Refusal::Expired:
      return tr(STR_TLS_EXPIRED);
    case Refusal::ClockNotSet:
      return tr(STR_TLS_CLOCK_NOT_SET);
    case Refusal::Other:
      return tr(STR_TLS_REFUSED);
  }
  return {};
}

}  // namespace server_trust
