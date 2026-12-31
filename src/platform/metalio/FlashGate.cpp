// Metalio E-Ink 4 Plus: the internal flash is written between two screen refreshes, never
// during one. A write or an erase stops both cores' cache, and with it the tasks that feed
// the panel, which cuts the waveform (SDK patch 0018). The maker's firmware keeps them apart
// too. NVS, updates and the font cache all go through these three functions; the linker
// sends them here (--wrap, platformio.ini).

#if defined(ORBITINK_DEVICE_METALIO_EINK4PLUS) && ORBITINK_DEVICE_METALIO_EINK4PLUS && !defined(SIMULATOR)

#include <driver/EpdiyDriver.h>
#include <esp_partition.h>

#include <algorithm>

extern "C" {
esp_err_t __real_esp_partition_write(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t __real_esp_partition_write_raw(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t __real_esp_partition_erase_range(const esp_partition_t*, size_t, size_t);
}

namespace {

// Longer than any refresh, redrawn once included. Past this wait the write goes
// ahead: a cut waveform is redrawn, a lost setting is not.
constexpr uint32_t MAX_WAIT_MS = 5000;
// Long erases let a waiting refresh through between two flash blocks.
constexpr size_t ERASE_STEP = 64 * 1024;

class BetweenRefreshes {
 public:
  BetweenRefreshes() : held_(freeink::epdiyBeginFlashWrite(MAX_WAIT_MS)) {}
  ~BetweenRefreshes() {
    if (held_) freeink::epdiyEndFlashWrite();
  }
  BetweenRefreshes(const BetweenRefreshes&) = delete;
  BetweenRefreshes& operator=(const BetweenRefreshes&) = delete;

 private:
  bool held_;
};

}  // namespace

extern "C" esp_err_t __wrap_esp_partition_write(const esp_partition_t* partition, size_t offset, const void* data,
                                                size_t size) {
  const BetweenRefreshes gate;
  return __real_esp_partition_write(partition, offset, data, size);
}

extern "C" esp_err_t __wrap_esp_partition_write_raw(const esp_partition_t* partition, size_t offset, const void* data,
                                                    size_t size) {
  const BetweenRefreshes gate;
  return __real_esp_partition_write_raw(partition, offset, data, size);
}

extern "C" esp_err_t __wrap_esp_partition_erase_range(const esp_partition_t* partition, size_t offset, size_t size) {
  do {
    const size_t step = std::min(size, ERASE_STEP);
    const BetweenRefreshes gate;
    const esp_err_t result = __real_esp_partition_erase_range(partition, offset, step);
    if (result != ESP_OK) return result;
    offset += step;
    size -= step;
  } while (size > 0);
  return ESP_OK;
}

#endif
