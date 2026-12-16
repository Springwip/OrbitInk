#pragma once

// EEGO A4: the FreeInk SDK's saved VCOM history (freeink-sdk UcVcom.cpp), read and reset
// from OrbitInk. The SDK has no read or reset API, so this mirrors its layout and its write
// order; a layout change reads as an empty history (the panel then runs on its stock value).
// Header-only so the native test drives it with a fake NVS (test/hal_vcom_nvs), which also
// reads the pinned SDK's UcVcom.cpp and fails when its namespace, keys, blob or write order
// no longer match these (VCOM-g).

#include <nvs.h>

#include <cstdint>
#include <cstring>

namespace vcom_nvs {

constexpr char SDK_NAMESPACE[] = "freeink_epd";
constexpr char HISTORY_KEY[] = "vcom_hist";
constexpr char PREVIOUS_KEY[] = "vcom_prev";
constexpr uint8_t READINGS = 3;

// The SDK's 4-byte blob: a count then the last three valid readings, newest first.
struct History {
  uint8_t count;
  uint8_t readings[READINGS];
};
static_assert(sizeof(History) == sizeof(uint32_t), "must match the SDK's VcomHistory blob");

// Same as the SDK's ucvcom::median3: the value the panel runs on once three readings exist.
constexpr uint8_t median3(const uint8_t a, const uint8_t b, const uint8_t c) {
  return a > b ? (b > c ? b : (a > c ? c : a)) : (a > c ? a : (b > c ? c : b));
}
static_assert(median3(0x3c, 0x3e, 0x3d) == 0x3d && median3(1, 1, 9) == 1 && median3(9, 1, 5) == 5);

// The SDK's loadHistory(): while "vcom_prev" exists (an update was cut before its last
// commit) it is the authoritative history. Returns false only when NVS answers with an
// error other than "missing", like the SDK, which then refuses to write.
inline bool load(const nvs_handle_t handle, History& history) {
  uint32_t previous = 0;
  const esp_err_t status = nvs_get_u32(handle, PREVIOUS_KEY, &previous);
  if (status == ESP_OK) {
    memcpy(&history, &previous, sizeof(history));
    return history.count <= READINGS;
  }
  if (status != ESP_ERR_NVS_NOT_FOUND) return false;
  size_t size = sizeof(history);
  const esp_err_t result = nvs_get_blob(handle, HISTORY_KEY, &history, &size);
  if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND && result != ESP_ERR_NVS_INVALID_LENGTH) return false;
  if (result != ESP_OK || size != sizeof(history) || history.count > READINGS) history = {};
  return true;
}

// Forgets every reading, so the panel goes back to the SDK's stock VCOM at its next start.
// Same three commits as the SDK's saveHistory(): a power cut at any point leaves either the
// old history (through "vcom_prev") or the empty one, never a mix.
inline bool clear(const nvs_handle_t handle) {
  History previous{};
  if (!load(handle, previous)) return false;
  uint32_t backup = 0;
  memcpy(&backup, &previous, sizeof(backup));
  if (nvs_set_u32(handle, PREVIOUS_KEY, backup) != ESP_OK || nvs_commit(handle) != ESP_OK) return false;
  const History empty{};
  if (nvs_set_blob(handle, HISTORY_KEY, &empty, sizeof(empty)) != ESP_OK || nvs_commit(handle) != ESP_OK) return false;
  if (nvs_erase_key(handle, PREVIOUS_KEY) != ESP_OK || nvs_commit(handle) != ESP_OK) return false;
  History after{};
  return load(handle, after) && after.count == 0;  // read back what the SDK will read
}

}  // namespace vcom_nvs
