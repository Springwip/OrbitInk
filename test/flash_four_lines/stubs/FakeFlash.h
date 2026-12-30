#pragma once

// A flash chip and its two controllers, for FlashFourLines.cpp.
#include <cstddef>
#include <cstdint>

struct esp_flash_t {
  uint32_t chip_id;
};
extern esp_flash_t* esp_flash_default_chip;

struct bootloader_qio_info_t {
  const char* manufacturer;
  uint8_t mfg_id;
  uint16_t flash_id;
  uint16_t id_mask;
  unsigned (*read_status_fn)();
  void (*write_status_fn)(unsigned);
  uint8_t status_qio_bit;
};
extern const bootloader_qio_info_t* bootloader_flash_qe_support_list;
extern uint8_t bootloader_flash_qe_list_count;
constexpr int CMD_WREN = 6;
uint32_t bootloader_execute_flash_command(uint8_t command, uint32_t, uint8_t, uint8_t);

enum esp_rom_spiflash_read_mode_t { ESP_ROM_SPIFLASH_QIO_MODE, ESP_ROM_SPIFLASH_DIO_MODE };
extern int g_rom_flashchip;
int esp_rom_spiflash_config_readmode(esp_rom_spiflash_read_mode_t mode);
inline int esp_rom_spiflash_wait_idle(int*) { return 0; }
inline uint32_t esp_rom_get_cpu_ticks_per_us() { return 240; }
inline int esp_cpu_get_core_id() { return 1; }
uint32_t esp_cpu_get_cycle_count();

constexpr uint32_t MALLOC_CAP_INTERNAL = 1;
constexpr uint32_t MALLOC_CAP_8BIT = 2;
void* heap_caps_malloc(size_t size, uint32_t caps);
void heap_caps_free(void* memory);

void spi_flash_disable_interrupts_caches_and_other_cpu();
void spi_flash_enable_interrupts_caches_and_other_cpu();
void spi_flash_disable_cache(uint32_t cpu, uint32_t* state);
void spi_flash_restore_cache(uint32_t cpu, uint32_t state);
int Cache_Invalidate_Addr(uintptr_t address, uint32_t size);

constexpr uint32_t SPI_MEM_FREAD_QIO = 1U << 24;
constexpr int SPI_MEM_CTRL_REG(const int controller) { return controller * 5; }
constexpr int SPI_MEM_CACHE_FCTRL_REG(const int controller) { return controller * 5 + 1; }
constexpr int SPI_MEM_USER_REG(const int controller) { return controller * 5 + 2; }
constexpr int SPI_MEM_USER1_REG(const int controller) { return controller * 5 + 3; }
constexpr int SPI_MEM_USER2_REG(const int controller) { return controller * 5 + 4; }
extern uint32_t fakeRegisters[10];
inline uint32_t REG_READ(const int reg) { return fakeRegisters[reg]; }
inline void REG_WRITE(const int reg, const uint32_t value) { fakeRegisters[reg] = value; }

#define IRAM_ATTR
