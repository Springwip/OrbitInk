#pragma once

// One INF line per new TLS connection: what the handshake takes from the internal heap and
// what the open connection keeps. Read by scripts/reader_metrics.py: keep the format.
//
//   TLS memory: internal <free>/<block> before, <free>/<block> after, low <n|unknown>,
//               psram <before>/<after>, <TLS version>, <cipher suite>
//
// "before" is read ahead of the TCP connection, "after" once the handshake is over with the
// connection open. "low" is the lowest free memory in between, for the whole system: other
// tasks count too. A connection that needs a second handshake is one window.

#include <Logging.h>

#include <cstdint>
#include <cstdio>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Memory.h>
#include <esp_heap_caps.h>
#endif

namespace tls_memory_log {

class Probe {
 public:
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  Probe()
      : before_(byteHeapSnapshot(MemoryPool::Internal)),
        psramBefore_(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
        watching_(heap_caps_monitor_local_minimum_free_size_start() == ESP_OK) {}
  ~Probe() { stop(); }
  Probe(const Probe&) = delete;
  Probe& operator=(const Probe&) = delete;

  void log(const char* version, const char* cipher) {
    char low[12] = "unknown";
    // Read before stop(), which brings back the minimum since the start.
    if (watching_) snprintf(low, sizeof(low), "%lu", static_cast<unsigned long>(heap_caps_get_minimum_free_size(CAPS)));
    stop();
    const auto after = byteHeapSnapshot(MemoryPool::Internal);
    LOG_INF("HTTP", "TLS memory: internal %lu/%lu before, %lu/%lu after, low %s, psram %lu/%lu, %s, %s",
            static_cast<unsigned long>(before_.free), static_cast<unsigned long>(before_.largest),
            static_cast<unsigned long>(after.free), static_cast<unsigned long>(after.largest), low,
            static_cast<unsigned long>(psramBefore_),
            static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), version, cipher);
  }

 private:
  static constexpr uint32_t CAPS = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

  void stop() {
    if (watching_) heap_caps_monitor_local_minimum_free_size_stop();
    watching_ = false;
  }

  ByteHeapSnapshot before_;
  size_t psramBefore_;
  bool watching_;
#endif
};

}  // namespace tls_memory_log
