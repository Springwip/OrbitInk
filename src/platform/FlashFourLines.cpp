#include "FlashFourLines.h"

#if FREEINK_DEVICE_EEGO_A4 && !defined(SIMULATOR)

#include <Logging.h>
#include <bootloader_flash_override.h>
#include <bootloader_flash_priv.h>
#include <esp_attr.h>
#include <esp_cpu.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_private/cache_utils.h>
#include <esp_rom_spiflash.h>
#include <esp_rom_sys.h>
#include <rom/cache.h>
#include <soc/spi_mem_reg.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

// The constants of the firmware, read from the flash through the cache.
extern "C" const uint8_t _rodata_start[];
extern "C" const uint8_t _rodata_end[];

namespace FlashFourLines {
namespace {

// The sample: blocks spread over the constants, each a whole number of cache lines.
constexpr size_t BLOCKS = 8;
constexpr size_t BLOCK_SIZE = 1024;
constexpr size_t BLOCK_WORDS = BLOCK_SIZE / sizeof(uint32_t);
constexpr int CHECKS = 4;

struct Sample {
  const volatile uint32_t* flash[BLOCKS];
  uint32_t* copy;
};

// What the ROM changes when it sets a read mode, for one of the two flash controllers.
struct Registers {
  uint32_t ctrl, cacheCtrl, user, user1, user2;
};

// From here to enable(), everything runs while the flash cannot be read: code in IRAM, data in RAM.

Registers IRAM_ATTR save(const int controller) {
  Registers saved;
  saved.ctrl = REG_READ(SPI_MEM_CTRL_REG(controller));
  saved.cacheCtrl = REG_READ(SPI_MEM_CACHE_FCTRL_REG(controller));
  saved.user = REG_READ(SPI_MEM_USER_REG(controller));
  saved.user1 = REG_READ(SPI_MEM_USER1_REG(controller));
  saved.user2 = REG_READ(SPI_MEM_USER2_REG(controller));
  return saved;
}

void IRAM_ATTR restore(const int controller, const Registers& saved) {
  REG_WRITE(SPI_MEM_CTRL_REG(controller), saved.ctrl);
  REG_WRITE(SPI_MEM_CACHE_FCTRL_REG(controller), saved.cacheCtrl);
  REG_WRITE(SPI_MEM_USER_REG(controller), saved.user);
  REG_WRITE(SPI_MEM_USER1_REG(controller), saved.user1);
  REG_WRITE(SPI_MEM_USER2_REG(controller), saved.user2);
}

// Same table and steps as the ESP-IDF bootloader (flash_qio_mode.c); the last entry fits any chip.
bool IRAM_ATTR setQuadEnableBit(const uint32_t chipId) {
  const uint8_t maker = chipId >> 16;
  const uint16_t model = chipId & 0xFFFF;
  int index = 0;
  while (index < bootloader_flash_qe_list_count - 1) {
    const bootloader_qio_info_t& entry = bootloader_flash_qe_support_list[index];
    if (entry.mfg_id == maker && (model & entry.id_mask) == (entry.flash_id & entry.id_mask)) break;
    ++index;
  }
  const bootloader_qio_info_t& chip = bootloader_flash_qe_support_list[index];
  const uint32_t bit = 1U << chip.status_qio_bit;
  const uint32_t status = chip.read_status_fn();
  if (status & bit) return true;
  bootloader_execute_flash_command(CMD_WREN, 0, 0, 0);
  chip.write_status_fn(status | bit);
  esp_rom_spiflash_wait_idle(&g_rom_flashchip);
  // cppcheck-suppress identicalConditionAfterEarlyExit ; read again from the chip
  return (chip.read_status_fn() & bit) != 0;
}

void IRAM_ATTR forgetCachedSample(const Sample& sample) {
  for (size_t block = 0; block < BLOCKS; ++block) {
    Cache_Invalidate_Addr(reinterpret_cast<uintptr_t>(sample.flash[block]), BLOCK_SIZE);
  }
}

// Reads the sample from the flash again: true when it is the copy.
bool IRAM_ATTR sampleMatches(const Sample& sample) {
  forgetCachedSample(sample);
  uint32_t difference = 0;
  for (size_t block = 0; block < BLOCKS; ++block) {
    const uint32_t* const copy = sample.copy + block * BLOCK_WORDS;
    for (size_t word = 0; word < BLOCK_WORDS; ++word) difference |= sample.flash[block][word] ^ copy[word];
  }
  return difference == 0;
}

// The flash is read through controller 0; controller 1 carries the commands and is left as found.
// noinline: inside its caller, it would run from the flash it stops.
Result IRAM_ATTR __attribute__((noinline)) switchToFourLines(const Sample& sample, const uint32_t chipId,
                                                             uint32_t& cyclesOnTwo, uint32_t& cyclesOnFour) {
  spi_flash_disable_interrupts_caches_and_other_cpu();
  const int cpu = esp_cpu_get_core_id();
  const Registers reads = save(0);
  const Registers commands = save(1);
  uint32_t cacheState = 0;

  Result result = Result::Unsupported;
  if (setQuadEnableBit(chipId)) {
    // Only this function runs: the cache can work for the sample alone.
    spi_flash_restore_cache(cpu, cacheState);
    uint32_t start = esp_cpu_get_cycle_count();
    bool same = sampleMatches(sample);
    cyclesOnTwo = esp_cpu_get_cycle_count() - start;
    spi_flash_disable_cache(cpu, &cacheState);

    esp_rom_spiflash_config_readmode(ESP_ROM_SPIFLASH_QIO_MODE);
    spi_flash_restore_cache(cpu, cacheState);
    start = esp_cpu_get_cycle_count();
    for (int check = 0; check < CHECKS; ++check) same = sampleMatches(sample) && same;
    cyclesOnFour = (esp_cpu_get_cycle_count() - start) / CHECKS;
    spi_flash_disable_cache(cpu, &cacheState);

    result = same ? Result::On : Result::Mismatch;
    if (!same) {
      esp_rom_spiflash_config_readmode(ESP_ROM_SPIFLASH_DIO_MODE);
      restore(0, reads);
      forgetCachedSample(sample);
    }
  }
  restore(1, commands);
  spi_flash_enable_interrupts_caches_and_other_cpu();
  return result;
}

const char* describe(const Result result) {
  switch (result) {
    case Result::On:
      return "on";
    case Result::AlreadyOn:
      return "on, from the bootloader";
    case Result::SkippedOnCrash:
      return "off after a crash";
    case Result::NoMemory:
      return "off, no memory for the check";
    case Result::Unsupported:
      return "off, refused by the chip";
    case Result::Mismatch:
      return "off, the check read other data";
  }
  return "";
}

Result run(const bool afterCrash, const uint32_t chipId, uint32_t& cyclesOnTwo, uint32_t& cyclesOnFour) {
  if (REG_READ(SPI_MEM_CTRL_REG(0)) & SPI_MEM_FREAD_QIO) return Result::AlreadyOn;
  if (afterCrash) return Result::SkippedOnCrash;

  Sample sample;
  sample.copy = static_cast<uint32_t*>(heap_caps_malloc(BLOCKS * BLOCK_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (!sample.copy) return Result::NoMemory;
  const uintptr_t first = (reinterpret_cast<uintptr_t>(_rodata_start) + BLOCK_SIZE - 1) & ~(BLOCK_SIZE - 1);
  const size_t stride =
      ((reinterpret_cast<uintptr_t>(_rodata_end) - BLOCK_SIZE - first) / (BLOCKS - 1)) & ~(BLOCK_SIZE - 1);
  for (size_t block = 0; block < BLOCKS; ++block) {
    const auto* const flash = reinterpret_cast<const uint32_t*>(first + block * stride);
    sample.flash[block] = flash;
    memcpy(sample.copy + block * BLOCK_WORDS, flash, BLOCK_SIZE);
  }
  const Result result = switchToFourLines(sample, chipId, cyclesOnTwo, cyclesOnFour);
  heap_caps_free(sample.copy);
  return result;
}

}  // namespace

Result enable(const bool afterCrash) {
  const uint32_t chipId = esp_flash_default_chip ? esp_flash_default_chip->chip_id : 0;
  uint32_t cyclesOnTwo = 0;
  uint32_t cyclesOnFour = 0;
  const Result result = run(afterCrash, chipId, cyclesOnTwo, cyclesOnFour);
  const uint32_t perMicrosecond = std::max<uint32_t>(esp_rom_get_cpu_ticks_per_us(), 1);
  LOG_INF("FLASH", "Four lines: %s (chip %06lx, 8 KB in %lu us on two lines, %lu us on four)", describe(result),
          static_cast<unsigned long>(chipId), static_cast<unsigned long>(cyclesOnTwo / perMicrosecond),
          static_cast<unsigned long>(cyclesOnFour / perMicrosecond));
  return result;
}

}  // namespace FlashFourLines

#else

namespace FlashFourLines {
Result enable(bool) { return Result::Unsupported; }
}  // namespace FlashFourLines

#endif
