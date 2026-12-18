#pragma once

// What HttpDownloader needs to log a new https connection (beta.4 J3-1), without depending
// on the trust code: server_trust::begin() installs the two readers on the device. Until
// then (simulator, host tests) no chain is ever counted and every request logs at DBG level.

#include <cstddef>
#include <cstdint>

namespace tls_chain_log {

using CountFn = uint32_t (*)();
using DescribeFn = void (*)(char* out, size_t capacity);

struct Readers {
  CountFn count = nullptr;
  DescribeFn describe = nullptr;
};

inline Readers& readers() {
  static Readers installed;
  return installed;
}

inline void install(const CountFn count, const DescribeFn describe) { readers() = Readers{count, describe}; }

// Grows by one per verified server certificate chain, i.e. per new https connection.
inline uint32_t verifiedChains() { return readers().count ? readers().count() : 0; }

// "P-256 ecdsa-sha384 < P-384 rsa-sha256", server's own certificate first; empty if unknown.
inline void describeLastChain(char* out, const size_t capacity) {
  if (capacity == 0) return;
  out[0] = '\0';
  if (readers().describe) readers().describe(out, capacity);
}

}  // namespace tls_chain_log
