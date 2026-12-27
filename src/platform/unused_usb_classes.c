// The Arduino core ships TinyUSB already compiled with every device class and the host stack.
// USB Drive needs mass storage only, but TinyUSB's class table names them all, so the linker kept
// their code and their static buffers (25 KB of internal RAM). These empty drivers take their
// place: each one declines every interface, which is what TinyUSB expects of a class the
// computer was not offered. The TinyUSB headers check the signatures. After an update, a
// function missing here brings the whole class back and the link fails on the duplicates.
#ifndef SIMULATOR
#include <sdkconfig.h>
#endif

#if CONFIG_TINYUSB_ENABLED && CONFIG_IDF_TARGET_ESP32S3
#include <tusb.h>

#include "class/audio/audio_device.h"
#include "class/dfu/dfu_device.h"
#include "class/dfu/dfu_rt_device.h"
#include "class/hid/hid_device.h"
#include "class/midi/midi_device.h"
#include "class/net/net_device.h"
#include "class/vendor/vendor_device.h"
#include "class/video/video_device.h"
#include "host/hcd.h"
#include "host/usbh.h"
#include "host/usbh_pvt.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"

#define UNUSED_CLASS(name)                                                                               \
  void name##_init(void) {}                                                                              \
  bool name##_deinit(void) { return true; }                                                              \
  void name##_reset(uint8_t rhport) {}                                                                   \
  uint16_t name##_open(uint8_t rhport, tusb_desc_interface_t const* itf, uint16_t max_len) { return 0; } \
  bool name##_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const* request) { return false; }

#define UNUSED_ENDPOINTS(name) \
  bool name##_xfer_cb(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t bytes) { return false; }

UNUSED_CLASS(audiod)
UNUSED_ENDPOINTS(audiod)
UNUSED_CLASS(dfu_moded)
UNUSED_CLASS(dfu_rtd)
UNUSED_CLASS(hidd)
UNUSED_ENDPOINTS(hidd)
UNUSED_CLASS(midid)
UNUSED_ENDPOINTS(midid)
UNUSED_CLASS(netd)
UNUSED_ENDPOINTS(netd)
UNUSED_CLASS(vendord)
UNUSED_ENDPOINTS(vendord)
UNUSED_CLASS(videod)
UNUSED_ENDPOINTS(videod)

bool audiod_xfer_isr(uint8_t rhport, uint8_t ep_addr, xfer_result_t result, uint32_t bytes) { return false; }
void audiod_sof_isr(uint8_t rhport, uint32_t frame_count) {}

// The reader is never a USB host.
void hcd_int_handler(uint8_t rhport, bool in_isr) {}
bool tuh_rhport_init(uint8_t rhport, const tusb_rhport_init_t* rh_init) { return false; }
bool tuh_deinit(uint8_t rhport) { return true; }
bool tuh_inited(void) { return false; }
bool usbh_edpt_claim(uint8_t dev_addr, uint8_t ep_addr) { return false; }
bool usbh_edpt_release(uint8_t dev_addr, uint8_t ep_addr) { return false; }
bool usbh_edpt_xfer_with_callback(uint8_t dev_addr, uint8_t ep_addr, uint8_t* buffer, uint16_t total_bytes,
                                  tuh_xfer_cb_t complete_cb, uintptr_t user_data) {
  return false;
}
#endif
