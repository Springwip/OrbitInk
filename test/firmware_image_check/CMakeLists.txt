# Newt audit n° 3: the image read back from the slot must be the image validated before
# writing. Drives FirmwareImageCheck.h over test buffers with injected read faults.
find_package(OpenSSL REQUIRED)
add_executable(FirmwareImageCheckTest
  FirmwareImageCheckTest.cpp
  ${REPO_ROOT}/src/network/FirmwareBoardTag.cpp
)
target_include_directories(FirmwareImageCheckTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src/network
)
target_compile_definitions(FirmwareImageCheckTest PRIVATE FREEINK_DEVICE_EEGO_A4=1)
# The stub maps mbedtls_sha256 to OpenSSL's SHA256_*, deprecated in OpenSSL 3.
target_compile_options(FirmwareImageCheckTest PRIVATE -Wno-deprecated-declarations)
target_link_libraries(FirmwareImageCheckTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(FirmwareImageCheckTest)
