find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(PNGDEC_SOURCE_DIR "" CACHE PATH "Existing pinned PNGdec source for host tests")
if(NOT PNGDEC_SOURCE_DIR)
  FetchContent_Declare(pngdec
    GIT_REPOSITORY https://github.com/bitbank2/PNGdec.git
    GIT_TAG 9a9c585fd39d148c5517597b02ce490e0fdb1bb4 # 1.1.6
    SOURCE_SUBDIR crossink-host-tests) # Skip the dependency's ESP-IDF CMake entry point.
  if(CMAKE_VERSION VERSION_LESS 3.18)
    # Older MakeAvailable ignores SOURCE_SUBDIR and enters the ESP-IDF project.
    FetchContent_GetProperties(pngdec)
    if(NOT pngdec_POPULATED)
      FetchContent_Populate(pngdec)
    endif()
  else()
    FetchContent_MakeAvailable(pngdec)
  endif()
  set(PNGDEC_SOURCE_DIR "${pngdec_SOURCE_DIR}")
endif()
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/patch_pngdec.py ${PNGDEC_SOURCE_DIR}
  RESULT_VARIABLE png_patch_result)
if(NOT png_patch_result EQUAL 0)
  message(FATAL_ERROR "PNGdec host dependency patch failed")
endif()
file(GLOB PNGDEC_SOURCES ${PNGDEC_SOURCE_DIR}/src/*.c)
add_library(pngdec_host STATIC ${PNGDEC_SOURCE_DIR}/src/PNGdec.cpp ${PNGDEC_SOURCES})
target_include_directories(pngdec_host PUBLIC ${PNGDEC_SOURCE_DIR}/src)
target_compile_definitions(pngdec_host PUBLIC __LINUX__ PNG_MAX_BUFFERED_PIXELS=16416)

add_executable(PngDecoderTest PngDecoderTest.cpp)
target_link_libraries(PngDecoderTest PRIVATE crosspoint_test_common GTest::gtest_main pngdec_host)
gtest_discover_tests(PngDecoderTest)
