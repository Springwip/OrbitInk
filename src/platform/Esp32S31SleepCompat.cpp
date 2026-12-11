// ESP32-S31 (Arduino 4.0 / ESP-IDF 6.1.1): esp_sleep.h declares
// esp_sleep_config_gpio_isolate(), but the S31 port does not build it yet
// (no SOC_GPIO_SUPPORT_SLP_SWITCH), so every caller fails to link. Until IDF
// ships it, do what the IDF version does on other chips: give every pad a
// sleep configuration with input and output off and no pulls. Pins the
// firmware must keep (rails, the wake key) are re-armed and held one by one
// afterwards, exactly as on the S3 (gpio_hold_en / esp_sleep_enable_ext*).
// Weak, so a later IDF definition wins without a source change.
#if defined(CROSSINK_DEVICE_METALIO_EINK4PLUS) && CROSSINK_DEVICE_METALIO_EINK4PLUS && !defined(SIMULATOR)

#include <driver/gpio.h>
#include <soc/soc_caps.h>

extern "C" __attribute__((weak)) void esp_sleep_config_gpio_isolate(void) {
  for (int pin = 0; pin < SOC_GPIO_PIN_COUNT; ++pin) {
    const auto gpio = static_cast<gpio_num_t>(pin);
    if (!GPIO_IS_VALID_GPIO(gpio)) continue;
    gpio_sleep_set_direction(gpio, GPIO_MODE_DISABLE);
    gpio_sleep_set_pull_mode(gpio, GPIO_FLOATING);
  }
}

#endif
