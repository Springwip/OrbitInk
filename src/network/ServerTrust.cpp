#include "ServerTrust.h"

#include <HalStorage.h>
#include <Logging.h>
#include <NetworkErrorHint.h>

#include <cstdint>
#include <cstdio>
#include <ctime>

#include "TlsChainLog.h"

#ifndef SIMULATOR
#include <Memory.h>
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

#ifndef SIMULATOR
// The roots learned by past connections survive deep sleep in RTC memory. Raw bytes, so
// that no constructor clears them at boot; tls_trust checks the magic number and the CRC.
RTC_NOINIT_ATTR alignas(4) uint8_t s_learnedRecord[sizeof(tls_trust::LearnedRootsRecord)];

void saveLearned() {
  tls_trust::LearnedRootsRecord record;
  tls_trust::saveLearnedRoots(record);
  memcpy(s_learnedRecord, &record, sizeof(record));
}

void prepareContext(WOLFSSL_CTX* ctx) {
  tls_trust::loadLearnedAnchors(ctx);
  tls_trust::loadExtraRoots(ctx);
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

bool isRootFileName(const char* name) {
  return endsWith(name, ".pem") || endsWith(name, ".crt") || endsWith(name, ".cer") || endsWith(name, ".der");
}

// Hands every certificate file of ORBITINK_CERTS_DIR to tls_trust, which keeps the
// certificates wolfSSL accepts; one log line per file says what became of it.
void readExtraRoots() {
  if (!Storage.exists(ORBITINK_CERTS_DIR)) return;
  HalFile dir = Storage.open(ORBITINK_CERTS_DIR);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    LOG_ERR("TLS", "%s is not a folder", ORBITINK_CERTS_DIR);
    return;
  }
  // One file at a time; the buffer is freed before the next connection needs the heap.
  auto buffer = makeUniqueNoThrow<uint8_t[]>(tls_trust::kMaxExtraRootFileBytes);
  if (!buffer) {
    LOG_ERR("TLS", "No memory to read %s", ORBITINK_CERTS_DIR);
    dir.close();
    return;
  }
  HalFile entry;
  while ((entry = dir.openNextFile())) {
    char name[128];
    entry.getName(name, sizeof(name));
    const size_t size = entry.fileSize();
    const bool directory = entry.isDirectory();
    if (directory || !isRootFileName(name)) {
      entry.close();
      if (!directory) LOG_INF("TLS", "Ignored %s/%s (not .pem, .crt, .cer or .der)", ORBITINK_CERTS_DIR, name);
      continue;
    }
    if (strlen(name) == sizeof(name) - 1) {
      entry.close();
      LOG_ERR("TLS", "Ignored a file of %s whose name is too long: %s...", ORBITINK_CERTS_DIR, name);
      continue;
    }
    if (size > tls_trust::kMaxExtraRootFileBytes) {
      entry.close();
      LOG_ERR("TLS", "Ignored %s/%s: %u bytes, more than %u", ORBITINK_CERTS_DIR, name, static_cast<unsigned>(size),
              static_cast<unsigned>(tls_trust::kMaxExtraRootFileBytes));
      continue;
    }
    const int read = entry.read(buffer.get(), size);
    entry.close();
    if (read != static_cast<int>(size)) {
      LOG_ERR("TLS", "Cannot read %s/%s", ORBITINK_CERTS_DIR, name);
      continue;
    }
    const tls_trust::ExtraRootFile file = tls_trust::addExtraRootFile(buffer.get(), size);
    if (file.tooLarge) {
      LOG_ERR("TLS", "Ignored %s/%s: the roots of %s exceed %u bytes", ORBITINK_CERTS_DIR, name, ORBITINK_CERTS_DIR,
              static_cast<unsigned>(tls_trust::kMaxExtraRootBytes));
    } else if (file.refused > 0) {
      LOG_ERR("TLS", "Root file %s/%s: %d certificate(s) kept, %d refused (damaged, expired or not a certificate)",
              ORBITINK_CERTS_DIR, name, file.kept, file.refused);
    } else {
      LOG_INF("TLS", "Root file %s/%s: %d certificate(s) kept", ORBITINK_CERTS_DIR, name, file.kept);
    }
  }
  dir.close();
}
#endif

}  // namespace

void begin() {
#ifndef SIMULATOR
  // Two linker symbols: compare them as addresses, not as pointers into one array.
  const uintptr_t bundleStart = reinterpret_cast<uintptr_t>(x509CrtBundleStart);
  const uintptr_t bundleEnd = reinterpret_cast<uintptr_t>(x509CrtBundleEnd);
  tls_trust::setBundle({x509CrtBundleStart, static_cast<size_t>(bundleEnd - bundleStart)});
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
  // J3-1: HttpDownloader logs each new connection with the keys of its chain.
  tls_chain_log::install(
      [] { return tls_trust::lastChainKeys().serial; },
      [](char* out, const size_t capacity) { tls_trust::formatChainKeys(tls_trust::lastChainKeys(), out, capacity); });
  LOG_INF("TLS", "Server certificates verified: %s roots kept, %u from the SD card",
          restored ? "learned" : "no learned", static_cast<unsigned>(tls_trust::extraRoots()));
#endif
}

int extraRootCount() {
#ifdef SIMULATOR
  return 0;
#else
  return static_cast<int>(tls_trust::extraRoots());
#endif
}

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
