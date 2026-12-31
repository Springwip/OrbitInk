# The SDK's SDMMC block device with SDK patch 0013, from a patched copy in the build tree,
# built once for the Metalio E-Ink 4 Plus and once as for the other SDMMC boards.
set(SD_SDK ${CMAKE_CURRENT_BINARY_DIR}/sdk)
set(SD_LIB libs/hardware/SDCardManager)
set(SD_PATCH 0013-metalio-sd-20mhz.patch)
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/sdk_patched_copy.py ${SD_SDK}
          --libs ${SD_LIB} --patches ${SD_PATCH}
  COMMAND_ERROR_IS_FATAL ANY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${REPO_ROOT}/patches/freeink-sdk/${SD_PATCH})

foreach(plus 0 1)
  add_executable(MetalioSdSpeedTest${plus} MetalioSdSpeedTest.cpp ${SD_SDK}/${SD_LIB}/src/SdmmcBlockDevice.cpp)
  target_include_directories(MetalioSdSpeedTest${plus} PRIVATE stubs ${SD_SDK}/${SD_LIB}/src)
  target_compile_definitions(MetalioSdSpeedTest${plus} PRIVATE FREEINK_DEVICE_METALIO_EINK4_PLUS=${plus})
  target_link_libraries(MetalioSdSpeedTest${plus} PRIVATE GTest::gtest_main)
  gtest_discover_tests(MetalioSdSpeedTest${plus} TEST_PREFIX plus${plus}.)
endforeach()
