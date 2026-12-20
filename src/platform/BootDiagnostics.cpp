#include "BootDiagnostics.h"

#include <Arduino.h>
#include <Logging.h>

#include "SilentRestart.h"

const char* resetReasonName(const esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON:
      return "POWERON";
    case ESP_RST_EXT:
      return "EXT";
    case ESP_RST_SW:
      return "SW";
    case ESP_RST_PANIC:
      return "PANIC";
    case ESP_RST_INT_WDT:
      return "INT_WDT";
    case ESP_RST_TASK_WDT:
      return "TASK_WDT";
    case ESP_RST_WDT:
      return "WDT";
    case ESP_RST_DEEPSLEEP:
      return "DEEPSLEEP";
    case ESP_RST_BROWNOUT:
      return "BROWNOUT";
    case ESP_RST_SDIO:
      return "SDIO";
    case ESP_RST_USB:
      return "USB";
    case ESP_RST_JTAG:
      return "JTAG";
    case ESP_RST_EFUSE:
      return "EFUSE";
    case ESP_RST_PWR_GLITCH:
      return "PWR_GLITCH";
    case ESP_RST_CPU_LOCKUP:
      return "CPU_LOCKUP";
    case ESP_RST_UNKNOWN:
    default:
      return "UNKNOWN";
  }
}

const char* wakeupCauseName(const esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_UNDEFINED:
      return "UNDEFINED";
    case ESP_SLEEP_WAKEUP_ALL:
      return "ALL";
    case ESP_SLEEP_WAKEUP_EXT0:
      return "EXT0";
    case ESP_SLEEP_WAKEUP_EXT1:
      return "EXT1";
    case ESP_SLEEP_WAKEUP_TIMER:
      return "TIMER";
    case ESP_SLEEP_WAKEUP_TOUCHPAD:
      return "TOUCHPAD";
    case ESP_SLEEP_WAKEUP_ULP:
      return "ULP";
    case ESP_SLEEP_WAKEUP_GPIO:
      return "GPIO";
    case ESP_SLEEP_WAKEUP_UART:
      return "UART";
    case ESP_SLEEP_WAKEUP_WIFI:
      return "WIFI";
    case ESP_SLEEP_WAKEUP_COCPU:
      return "COCPU";
    case ESP_SLEEP_WAKEUP_COCPU_TRAP_TRIG:
      return "COCPU_TRAP";
    case ESP_SLEEP_WAKEUP_BT:
      return "BT";
    default:
      return "UNKNOWN";
  }
}

const char* wakeupRouteName(const HalGPIO::WakeupReason reason) {
  switch (reason) {
    case HalGPIO::WakeupReason::PowerButton:
      return "PowerButton";
    case HalGPIO::WakeupReason::AfterFlash:
      return "AfterFlash";
    case HalGPIO::WakeupReason::AfterUSBPower:
      return "AfterUSBPower";
    case HalGPIO::WakeupReason::Other:
    default:
      return "Other";
  }
}

// The wake route a silent restart reports in the diagnostics journal and power.csv:
// these restarts are the firmware's own (memory reclaim, network boots), not wakes.
const char* silentRestartRouteName(const uint32_t target) {
  switch (target) {
    case 0:
      return "RestartHome";
    case 1:
      return "RestartReader";
    case static_cast<uint32_t>(NetworkBootTarget::OTA):
      return "RestartOTA";
    case static_cast<uint32_t>(NetworkBootTarget::OPDS):
      return "RestartOPDS";
    case static_cast<uint32_t>(NetworkBootTarget::KOREADER_SYNC):
    case static_cast<uint32_t>(NetworkBootTarget::KOREADER_AUTH):
      return "RestartKOReader";
    case static_cast<uint32_t>(NetworkBootTarget::FILE_TRANSFER):
      return "RestartTransfer";
    case static_cast<uint32_t>(NetworkBootTarget::MANAGE_FONTS):
    case static_cast<uint32_t>(NetworkBootTarget::DOWNLOAD_ASSETS):
    case static_cast<uint32_t>(NetworkBootTarget::PLUGINS):
      return "RestartDownloads";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_SYNC):
      return "RestartSync";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_DOWNLOAD):
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_CATALOG):
      return "RestartCatalog";
    case static_cast<uint32_t>(NetworkBootTarget::BOOKORBIT_HOME_REFRESH):
      return "RestartHomeRefresh";
    default:
      return "Restart";
  }
}

void logMemoryStats(const char* phase) {
#if defined(BOARD_HAS_PSRAM)
  LOG_INF("MEM", "%s: heap free=%u total=%u min=%u maxAlloc=%u psram free=%u total=%u min=%u maxAlloc=%u", phase,
          ESP.getFreeHeap(), ESP.getHeapSize(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), ESP.getFreePsram(),
          ESP.getPsramSize(), ESP.getMinFreePsram(), ESP.getMaxAllocPsram());
#else
  LOG_INF("MEM", "%s: heap free=%u total=%u min=%u maxAlloc=%u", phase, ESP.getFreeHeap(), ESP.getHeapSize(),
          ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
#endif
}
