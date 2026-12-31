#include "UsbPolling.h"

#if defined(ORBITINK_DEVICE_METALIO_EINK4PLUS) && ORBITINK_DEVICE_METALIO_EINK4PLUS && !defined(SIMULATOR)

#include <Logging.h>
#include <driver/EpdiyDriver.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <hal/usb_serial_jtag_ll.h>

namespace {
constexpr uint64_t PERIOD_US = 10000;
// A listening computer asks every 8 us.
constexpr uint32_t OPEN_US = 20;
esp_timer_handle_t timer = nullptr;

// Arduino changes the same register from the other core and can put the request back.
void maskPolls() {
  do {
    usb_serial_jtag_ll_disable_intr_mask(USB_SERIAL_JTAG_INTR_TOKEN_REC_IN_EP1);
    esp_rom_delay_us(1);
  } while (usb_serial_jtag_ll_get_intr_ena_status() & USB_SERIAL_JTAG_INTR_TOKEN_REC_IN_EP1);
}

// Never during a refresh: the lock that keeps flash writes out of it does the same here.
void letPollsThrough(void*) {
  if (!freeink::epdiyBeginFlashWrite(0)) return;
  usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_TOKEN_REC_IN_EP1);
  esp_rom_delay_us(OPEN_US);
  maskPolls();
  freeink::epdiyEndFlashWrite();
}
}  // namespace

void metalio_usb::holdPolls() { maskPolls(); }

void metalio_usb::spacePolls(const bool plugged) {
  if (!timer) {
    const esp_timer_create_args_t args = {.callback = letPollsThrough, .name = "usb_polls"};
    if (esp_timer_create(&args, &timer) != ESP_OK) {
      LOG_ERR("USB", "No timer: a listening computer will cut the screen refreshes");
      return;
    }
  }
  if (plugged == esp_timer_is_active(timer)) return;
  if (plugged) {
    esp_timer_start_periodic(timer, PERIOD_US);
  } else {
    esp_timer_stop(timer);
  }
}

#else

void metalio_usb::holdPolls() {}
void metalio_usb::spacePolls(bool) {}

#endif
