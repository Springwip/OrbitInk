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
#include <mbedtls/x509.h>

#include <cstring>

// ESP-IDF's root bundle, ~69 KB of names and keys.
extern const uint8_t x509CrtBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t x509CrtBundleEnd[] asm("_binary_x509_crt_bundle_end");
#endif

namespace server_trust {
namespace {

#ifndef SIMULATOR
bool endsWith(const char* name, const char* suffix) {
  const size_t length = strlen(name);
  const size_t suffixLength = strlen(suffix);
  return length >= suffixLength && strcasecmp(name + length - suffixLength, suffix) == 0;
}

bool isRootFileName(const char* name) {
  return endsWith(name, ".pem") || endsWith(name, ".crt") || endsWith(name, ".cer") || endsWith(name, ".der");
}

// Hands every certificate file of ORBITINK_CERTS_DIR to tls_trust, which keeps the
// certificates Mbed TLS can read; one log line per file says what became of it.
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
  readExtraRoots();
  freeink::SecureClient::setDefaultTrust({tls_trust::trustedCa, tls_trust::verifyCertificate});
  network_error_hint::install([] { return refusalMessage(latestRefusal()); });
  // J3-1: HttpDownloader logs each new connection with the keys of its chain.
  tls_chain_log::install(
      [] { return tls_trust::lastChainKeys().serial; },
      [](char* out, const size_t capacity) { tls_trust::formatChainKeys(tls_trust::lastChainKeys(), out, capacity); });
  LOG_INF("TLS", "Server certificates verified: %u roots from the SD card",
          static_cast<unsigned>(tls_trust::extraRoots()));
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
  const uint32_t flags = freeink::SecureClient::lastCertificateRefusal();
  if (flags == 0) return Refusal::None;
  if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) return Refusal::UnknownAuthority;
  if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return Refusal::OtherHost;
  if (flags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE)) {
    // Before 2025 the clock was never set: every certificate looks invalid.
    constexpr time_t kEarliestPlausible = 1735689600;  // 2025-01-01 UTC
    return time(nullptr) < kEarliestPlausible ? Refusal::ClockNotSet : Refusal::Expired;
  }
  return Refusal::Other;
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
