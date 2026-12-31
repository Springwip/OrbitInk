# The keys of the Metalio E-Ink 4 Plus, from the I2C expander and the touch panel to HalGPIO.
# The SDK's decoder comes from a patched copy in the build tree, as the firmware builds it.
set(KEYS_SDK ${CMAKE_CURRENT_BINARY_DIR}/sdk)
set(KEYS_LIBS libs/hardware/InputManager libs/hardware/BoardConfig)
set(KEYS_PATCHES 0004-metalio-touch-retry.patch 0016-metalio-i2c-100khz.patch)
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/sdk_patched_copy.py ${KEYS_SDK}
          --libs ${KEYS_LIBS} --patches ${KEYS_PATCHES}
  COMMAND_ERROR_IS_FATAL ANY)
foreach(patch ${KEYS_PATCHES})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${REPO_ROOT}/patches/freeink-sdk/${patch})
endforeach()

add_executable(MetalioKeysTest
  MetalioKeysTest.cpp
  ${REPO_ROOT}/lib/hal/HalGPIO.cpp
  ${REPO_ROOT}/lib/hal/InputWake.cpp
  ${KEYS_SDK}/libs/hardware/InputManager/src/InputManager.cpp
)
target_include_directories(MetalioKeysTest PRIVATE
  stubs ${REPO_ROOT}/test/input_wake/stubs ${REPO_ROOT}/lib/hal ${REPO_ROOT}/include
  ${KEYS_SDK}/libs/hardware/InputManager/include
  ${KEYS_SDK}/libs/hardware/BoardConfig/include
)
target_compile_definitions(MetalioKeysTest PRIVATE ARDUINO_ARCH_ESP32=1 FREEINK_DEVICE_METALIO_EINK4_PLUS=1
  FREEINK_METALIO_PLUS_FRONT_PAGE_KEYS=1 ORBITINK_DEVICE_METALIO_EINK4PLUS=1 ORBITINK_APP_CAP_USB_DRIVE=0)
target_compile_options(MetalioKeysTest PRIVATE -Wno-unused-parameter -Wno-pedantic)
target_link_libraries(MetalioKeysTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(MetalioKeysTest)
