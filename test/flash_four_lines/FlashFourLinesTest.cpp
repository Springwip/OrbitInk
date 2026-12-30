#include <FakeFlash.h>
#include <FlashFourLines.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

using FlashFourLines::Result;

// The constants of the firmware: what the cache serves, reloaded from `chip` when invalidated.
constexpr size_t CONSTANTS = 256 * 1024;
extern "C" {
alignas(1024) uint8_t fakeConstants[CONSTANTS];
}
// The linker names of the reader, given to the fake constants.
asm(".globl _rodata_start\n.set _rodata_start, fakeConstants\n"
    ".globl _rodata_end\n.set _rodata_end, fakeConstants + 262144\n");

uint32_t fakeRegisters[10];
int g_rom_flashchip;
esp_flash_t* esp_flash_default_chip;
const bootloader_qio_info_t* bootloader_flash_qe_support_list;
uint8_t bootloader_flash_qe_list_count;

namespace {

struct Chip {
  std::vector<uint8_t> content;
  esp_flash_t info{0xC84018};
  unsigned status = 0;
  bool writeEnabled = false;
  bool acceptsQuadBit = true;
  int damagedReads = 0;  // block reloads over four lines that come back wrong
  int statusWrites = 0;
  bool memory = true;
  bool stopped = false;  // interrupts and the other core
  bool cache = true;
  int stops = 0;
  uint32_t cycles = 0;
} chip;

bool onFour() { return (fakeRegisters[0] & SPI_MEM_FREAD_QIO) != 0; }
unsigned readStatus() {
  EXPECT_FALSE(chip.cache);
  return chip.status;
}
void writeStatus(const unsigned value) {
  EXPECT_FALSE(chip.cache);
  EXPECT_TRUE(chip.writeEnabled);
  chip.writeEnabled = false;
  chip.statusWrites++;
  if (chip.acceptsQuadBit) chip.status = value;
}
unsigned otherChip() {
  ADD_FAILURE() << "the entry of another chip was used";
  return 0;
}

const bootloader_qio_info_t CHIPS[] = {
    {"Other", 0xC2, 0x2000, 0xFF00, otherChip, writeStatus, 6},
    {nullptr, 0xFF, 0xFFFF, 0xFFFF, readStatus, writeStatus, 1},
};

class FlashFourLinesTest : public testing::Test {
 protected:
  void SetUp() override {
    chip = Chip();
    chip.content.resize(CONSTANTS);
    for (size_t i = 0; i < CONSTANTS; ++i) chip.content[i] = static_cast<uint8_t>(i * 31 + (i >> 8));
    std::copy(chip.content.begin(), chip.content.end(), fakeConstants);
    for (size_t i = 0; i < std::size(fakeRegisters); ++i) fakeRegisters[i] = 100 + i;
    std::copy(std::begin(fakeRegisters), std::end(fakeRegisters), before);
    esp_flash_default_chip = &chip.info;
    bootloader_flash_qe_support_list = CHIPS;
    bootloader_flash_qe_list_count = std::size(CHIPS);
  }
  void TearDown() override {
    EXPECT_FALSE(chip.stopped);
    EXPECT_TRUE(chip.cache);
    EXPECT_TRUE(std::equal(before + 5, before + 10, fakeRegisters + 5)) << "the command controller changed";
    EXPECT_TRUE(std::equal(chip.content.begin(), chip.content.end(), fakeConstants)) << "damaged data stayed in cache";
  }
  void expectTwoLines() const { EXPECT_TRUE(std::equal(before, before + 5, fakeRegisters)); }

  uint32_t before[10];
};

}  // namespace

uint32_t bootloader_execute_flash_command(const uint8_t command, uint32_t, uint8_t, uint8_t) {
  EXPECT_EQ(command, CMD_WREN);
  EXPECT_FALSE(chip.cache);
  chip.writeEnabled = true;
  return 0;
}
int esp_rom_spiflash_config_readmode(const esp_rom_spiflash_read_mode_t mode) {
  EXPECT_TRUE(chip.stopped);
  EXPECT_FALSE(chip.cache) << "the read mode changed under a working cache";
  for (int controller = 0; controller < 2; ++controller) {
    for (int i = 0; i < 5; ++i) fakeRegisters[controller * 5 + i] = 900 + i;
    if (mode == ESP_ROM_SPIFLASH_QIO_MODE) fakeRegisters[controller * 5] |= SPI_MEM_FREAD_QIO;
  }
  return 0;
}
uint32_t esp_cpu_get_cycle_count() { return chip.cycles += 240; }
void* heap_caps_malloc(const size_t size, uint32_t) { return chip.memory ? malloc(size) : nullptr; }
void heap_caps_free(void* memory) { free(memory); }
void spi_flash_disable_interrupts_caches_and_other_cpu() {
  chip.stopped = true;
  chip.cache = false;
  chip.stops++;
}
void spi_flash_enable_interrupts_caches_and_other_cpu() {
  EXPECT_FALSE(chip.cache);
  chip.stopped = false;
  chip.cache = true;
}
void spi_flash_disable_cache(uint32_t, uint32_t*) { chip.cache = false; }
void spi_flash_restore_cache(uint32_t, uint32_t) { chip.cache = true; }
int Cache_Invalidate_Addr(const uintptr_t address, const uint32_t size) {
  const size_t offset = address - reinterpret_cast<uintptr_t>(fakeConstants);
  EXPECT_LE(offset + size, CONSTANTS);
  std::copy_n(chip.content.begin() + offset, size, fakeConstants + offset);
  if (onFour() && chip.damagedReads > 0) {
    chip.damagedReads--;
    fakeConstants[offset + size - 1] ^= 0x10;
  }
  return 0;
}

TEST_F(FlashFourLinesTest, SwitchesAndSetsTheQuadBitOnce) {
  EXPECT_EQ(FlashFourLines::enable(false), Result::On);
  EXPECT_TRUE(onFour());
  EXPECT_EQ(chip.status, 2u);
  EXPECT_EQ(chip.statusWrites, 1);

  // The next start: the chip kept its bit, the controllers did not.
  std::copy(std::begin(before), std::end(before), fakeRegisters);
  EXPECT_EQ(FlashFourLines::enable(false), Result::On);
  EXPECT_EQ(chip.statusWrites, 1);
}

TEST_F(FlashFourLinesTest, KeepsTheOtherStatusBits) {
  chip.status = 0x41;
  EXPECT_EQ(FlashFourLines::enable(false), Result::On);
  EXPECT_EQ(chip.status, 0x43u);
}

TEST_F(FlashFourLinesTest, OneWrongReadBringsTwoLinesBack) {
  chip.damagedReads = 1;
  EXPECT_EQ(FlashFourLines::enable(false), Result::Mismatch);
  expectTwoLines();
}

TEST_F(FlashFourLinesTest, WrongReadsOnlyBringTwoLinesBack) {
  chip.damagedReads = 1000;
  EXPECT_EQ(FlashFourLines::enable(false), Result::Mismatch);
  expectTwoLines();
}

TEST_F(FlashFourLinesTest, ARefusedQuadBitLeavesTwoLines) {
  chip.acceptsQuadBit = false;
  EXPECT_EQ(FlashFourLines::enable(false), Result::Unsupported);
  expectTwoLines();
}

TEST_F(FlashFourLinesTest, NothingIsTouchedAfterACrashOrWithoutMemory) {
  EXPECT_EQ(FlashFourLines::enable(true), Result::SkippedOnCrash);
  chip.memory = false;
  EXPECT_EQ(FlashFourLines::enable(false), Result::NoMemory);
  EXPECT_EQ(chip.stops, 0);
  EXPECT_EQ(chip.statusWrites, 0);
  expectTwoLines();
}

TEST_F(FlashFourLinesTest, ABootloaderAlreadyOnFourLinesIsLeftAlone) {
  fakeRegisters[0] |= SPI_MEM_FREAD_QIO;
  EXPECT_EQ(FlashFourLines::enable(false), Result::AlreadyOn);
  EXPECT_EQ(chip.stops, 0);
}
