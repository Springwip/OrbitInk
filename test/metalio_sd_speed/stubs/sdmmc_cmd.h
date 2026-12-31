#pragma once
#include <cstddef>
#include <vector>

#include "driver/sdmmc_host.h"

// A card that answers up to a given speed (0: no card).
struct sdmmc_card_t {
  sdmmc_host_t host;
  struct {
    int capacity;
  } csd;
};
namespace fakeCard {
inline int maxKhz = 0;
inline std::vector<int> attempts;
}  // namespace fakeCard
inline esp_err_t sdmmc_card_init(const sdmmc_host_t* host, sdmmc_card_t* card) {
  fakeCard::attempts.push_back(host->max_freq_khz);
  card->host = *host;
  const bool answers = host->max_freq_khz <= fakeCard::maxKhz;
  card->csd.capacity = answers ? 1024 : 0;
  return answers ? ESP_OK : ESP_FAIL;
}
inline esp_err_t sdmmc_read_sectors(sdmmc_card_t*, void*, size_t, size_t) { return ESP_OK; }
inline esp_err_t sdmmc_write_sectors(sdmmc_card_t*, const void*, size_t, size_t) { return ESP_OK; }
