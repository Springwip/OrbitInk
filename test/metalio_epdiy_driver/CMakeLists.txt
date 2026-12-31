# The SDK's 4 Plus display driver over EPDiy's real diffing and waveform tables, on a modelled
# panel. The sources come from a patched copy in the build tree, as the firmware builds them.
set(EPDIY_SDK ${CMAKE_CURRENT_BINARY_DIR}/sdk)
set(EPDIY_LIBS libs/display/FreeInkDisplay libs/display/epdiy libs/hardware/MetalioPlusBoard
  libs/hardware/BoardConfig)
set(EPDIY_PATCHES
  0011-epdiy-refused-framebuffers.patch
  0016-metalio-i2c-100khz.patch
  0017-metalio-maker-vcom.patch
  0018-metalio-flash-writes-between-refreshes.patch
  0020-metalio-faster-screen-changes.patch
  0021-metalio-black-of-fast-refreshes.patch
  0022-metalio-display-failures.patch
)
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/sdk_patched_copy.py ${EPDIY_SDK}
          --libs ${EPDIY_LIBS} --patches ${EPDIY_PATCHES}
  COMMAND_ERROR_IS_FATAL ANY)
foreach(patch ${EPDIY_PATCHES})
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${REPO_ROOT}/patches/freeink-sdk/${patch})
endforeach()

set(EPDIY_SRC ${EPDIY_SDK}/libs/display/epdiy/src)
add_library(MetalioEpdiy STATIC
  ${EPDIY_SRC}/highlevel.c
  ${EPDIY_SRC}/waveforms/my_waveform.c
  ${EPDIY_SRC}/waveforms/my_waveform_trim.c
)
target_include_directories(MetalioEpdiy PUBLIC
  stubs ${REPO_ROOT}/test/metalio_hl_init/stubs ${EPDIY_SRC} ${EPDIY_SRC}/waveforms)
target_compile_options(MetalioEpdiy PRIVATE -w)

add_executable(MetalioEpdiyDriverTest
  MetalioEpdiyDriverTest.cpp
  Glass.cpp
  ${EPDIY_SDK}/libs/display/FreeInkDisplay/src/driver/EpdiyDriver.cpp
)
target_include_directories(MetalioEpdiyDriverTest PRIVATE
  stubs ${EPDIY_SDK}/libs/display/FreeInkDisplay/src/driver
  ${REPO_ROOT}/test/a4_image_page_refresh/stubs ${REPO_ROOT}/src/activities/reader)
target_compile_definitions(MetalioEpdiyDriverTest PRIVATE FREEINK_DEVICE_METALIO_EINK4_PLUS=1)
target_compile_options(MetalioEpdiyDriverTest PRIVATE -Wno-unused-parameter -Wno-pedantic
  -Wno-missing-field-initializers)
target_link_libraries(MetalioEpdiyDriverTest PRIVATE MetalioEpdiy GTest::gtest_main)
# The driver keeps its state for the life of the program: each test runs in a process of its own.
gtest_discover_tests(MetalioEpdiyDriverTest)
