#include "WifiPolicy.h"

#if defined(CROSSINK_DEVICE_METALIO_EINK4PLUS) && CROSSINK_DEVICE_METALIO_EINK4PLUS && !defined(SIMULATOR)

#include <Logging.h>
#include <WiFi.h>
#include <esp_wifi.h>

namespace metalio_wifi {

void installStationPolicy() {
  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t) {
        const esp_err_t protocol =
            esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
        const esp_err_t powerSave = esp_wifi_set_ps(WIFI_PS_NONE);
        const bool txPower = WiFi.setTxPower(WIFI_POWER_15dBm);
        LOG_INF("WIFI", "Metalio 4 Plus station policy: b/g/n %s, power save off %s, 15 dBm %s",
                protocol == ESP_OK ? "ok" : "failed", powerSave == ESP_OK ? "ok" : "failed", txPower ? "ok" : "failed");
      },
      ARDUINO_EVENT_WIFI_STA_START);
}

}  // namespace metalio_wifi

#else

namespace metalio_wifi {
void installStationPolicy() {}
}  // namespace metalio_wifi

#endif
