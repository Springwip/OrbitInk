add_executable(VcomNvsTest VcomNvsTest.cpp)
target_include_directories(VcomNvsTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/lib/hal)
target_link_libraries(VcomNvsTest PRIVATE GTest::gtest_main)
gtest_discover_tests(VcomNvsTest)
target_compile_definitions(VcomNvsTest PRIVATE
  ORBITINK_SDK_UCVCOM="${REPO_ROOT}/freeink-sdk/libs/display/FreeInkDisplay/src/driver/UcVcom.cpp"
  ORBITINK_SDK_A4_DRIVER_H="${REPO_ROOT}/freeink-sdk/libs/display/FreeInkDisplay/src/driver/Uc8279cA4Driver.h")
