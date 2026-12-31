#pragma once
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0, ESP_FAIL = -1;
constexpr int SDMMC_FREQ_DEFAULT = 20000, SDMMC_FREQ_HIGHSPEED = 40000;
constexpr int SDMMC_SLOT_FLAG_INTERNAL_PULLUP = 1;
struct sdmmc_host_t {
  int slot = 0, max_freq_khz = SDMMC_FREQ_DEFAULT;
};
struct sdmmc_slot_config_t {
  int width = 0, clk = 0, cmd = 0, d0 = 0, d1 = 0, d2 = 0, d3 = 0, flags = 0;
};
#define SDMMC_HOST_DEFAULT() \
  sdmmc_host_t {}
#define SDMMC_SLOT_CONFIG_DEFAULT() \
  sdmmc_slot_config_t {}
inline esp_err_t sdmmc_host_init() { return ESP_OK; }
namespace fakeCard {
inline int width = 0;
}
inline esp_err_t sdmmc_host_init_slot(int, const sdmmc_slot_config_t* slot) {
  fakeCard::width = slot->width;
  return ESP_OK;
}
inline esp_err_t sdmmc_host_deinit() { return ESP_OK; }
inline const char* esp_err_to_name(esp_err_t) { return ""; }
