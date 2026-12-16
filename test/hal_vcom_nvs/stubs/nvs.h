#pragma once
// Fake ESP-IDF NVS for VcomNvsTest: one namespace, values staged until nvs_commit(), and
// a power cut after a chosen number of commits (later writes and commits fail).
#include <cstddef>
#include <cstdint>
using esp_err_t = int;
using nvs_handle_t = unsigned;
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = -1;
constexpr esp_err_t ESP_ERR_NVS_NOT_FOUND = 0x1102;
constexpr esp_err_t ESP_ERR_NVS_INVALID_LENGTH = 0x110c;
esp_err_t nvs_get_u32(nvs_handle_t, const char* key, uint32_t* out);
esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* out, size_t* size);
esp_err_t nvs_set_u32(nvs_handle_t, const char* key, uint32_t value);
esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* value, size_t size);
esp_err_t nvs_erase_key(nvs_handle_t, const char* key);
esp_err_t nvs_commit(nvs_handle_t);
