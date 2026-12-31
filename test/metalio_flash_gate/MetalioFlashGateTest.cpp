#include <driver/EpdiyDriver.h>
#include <esp_partition.h>
#include <gtest/gtest.h>

#include <string>
#include <vector>

extern "C" {
esp_err_t __wrap_esp_partition_write(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t __wrap_esp_partition_write_raw(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t __wrap_esp_partition_erase_range(const esp_partition_t*, size_t, size_t);
}

namespace {

// What the display and the flash saw, in order.
std::vector<std::string> events;
bool displayReady = true;
size_t failAt = SIZE_MAX;
constexpr esp_err_t FLASH_ERROR = 5;
const esp_partition_t partition;

esp_err_t flash(const char* name, size_t offset, size_t size) {
  events.push_back(std::string(name) + " " + std::to_string(offset) + "+" + std::to_string(size));
  return offset == failAt ? FLASH_ERROR : ESP_OK;
}

class MetalioFlashGate : public testing::Test {
 protected:
  void SetUp() override {
    events.clear();
    displayReady = true;
    failAt = SIZE_MAX;
  }
};

}  // namespace

namespace freeink {
bool epdiyBeginFlashWrite(uint32_t) {
  if (displayReady) events.push_back("begin");
  return displayReady;
}
void epdiyEndFlashWrite() { events.push_back("end"); }
}  // namespace freeink

extern "C" {
esp_err_t __real_esp_partition_write(const esp_partition_t*, size_t offset, const void*, size_t size) {
  return flash("write", offset, size);
}
esp_err_t __real_esp_partition_write_raw(const esp_partition_t*, size_t offset, const void*, size_t size) {
  return flash("raw", offset, size);
}
esp_err_t __real_esp_partition_erase_range(const esp_partition_t*, size_t offset, size_t size) {
  return flash("erase", offset, size);
}
}

using Events = std::vector<std::string>;

TEST_F(MetalioFlashGate, WritesRunBetweenRefreshes) {
  EXPECT_EQ(__wrap_esp_partition_write(&partition, 32, "x", 1), ESP_OK);
  EXPECT_EQ(__wrap_esp_partition_write_raw(&partition, 64, "x", 1), ESP_OK);
  EXPECT_EQ(events, (Events{"begin", "write 32+1", "end", "begin", "raw 64+1", "end"}));
}

TEST_F(MetalioFlashGate, LongEraseLetsARefreshThroughBetweenBlocks) {
  EXPECT_EQ(__wrap_esp_partition_erase_range(&partition, 4096, 65536 + 4096), ESP_OK);
  EXPECT_EQ(events, (Events{"begin", "erase 4096+65536", "end", "begin", "erase 69632+4096", "end"}));
}

TEST_F(MetalioFlashGate, EraseStopsAtTheFirstErrorAndReleasesTheDisplay) {
  failAt = 65536;
  EXPECT_EQ(__wrap_esp_partition_erase_range(&partition, 0, 3 * 65536), FLASH_ERROR);
  EXPECT_EQ(events, (Events{"begin", "erase 0+65536", "end", "begin", "erase 65536+65536", "end"}));
}

TEST_F(MetalioFlashGate, EmptyEraseReachesTheDriver) {
  EXPECT_EQ(__wrap_esp_partition_erase_range(&partition, 0, 0), ESP_OK);
  EXPECT_EQ(events, (Events{"begin", "erase 0+0", "end"}));
}

TEST_F(MetalioFlashGate, BeforeTheDisplayStartsTheWriteGoesAhead) {
  displayReady = false;
  EXPECT_EQ(__wrap_esp_partition_write(&partition, 0, "x", 1), ESP_OK);
  EXPECT_EQ(events, (Events{"write 0+1"}));
}
