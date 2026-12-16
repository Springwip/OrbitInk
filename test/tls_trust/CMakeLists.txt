find_package(PkgConfig)
if(PkgConfig_FOUND)
  pkg_check_modules(WOLFSSL IMPORTED_TARGET wolfssl)
endif()
if(NOT WOLFSSL_FOUND)
  if(ORBITINK_REQUIRE_WOLFSSL)
    message(FATAL_ERROR "wolfSSL not found, and ORBITINK_REQUIRE_WOLFSSL forbids skipping TlsTrustTest")
  endif()
  message(STATUS "wolfSSL not found: skipping TlsTrustTest")
  return()
endif()

include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_LIBRARIES PkgConfig::WOLFSSL)
check_cxx_source_compiles("#include <wolfssl/options.h>
#include <wolfssl/ssl.h>
int main() { return wolfSSL_check_ip_address(nullptr, \"127.0.0.1\"); }" TLS_TRUST_HOST_HAS_CHECK_IP_ADDRESS)
unset(CMAKE_REQUIRED_LIBRARIES)

add_executable(TlsTrustTest TlsTrustTest.cpp ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
if(TLS_TRUST_HOST_HAS_CHECK_IP_ADDRESS)
  target_compile_definitions(TlsTrustTest PRIVATE TLS_TRUST_HOST_HAS_CHECK_IP_ADDRESS=1)
endif()
target_include_directories(TlsTrustTest PRIVATE ${REPO_ROOT}/lib/TlsTrust ${REPO_ROOT}/lib/Memory)
target_compile_definitions(TlsTrustTest PRIVATE TLS_TRUST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_compile_options(TlsTrustTest PRIVATE -include wolfssl/options.h)
target_link_libraries(TlsTrustTest PRIVATE PkgConfig::WOLFSSL GTest::gtest_main)
gtest_discover_tests(TlsTrustTest)

# The same tests against wolfSSL as the firmware builds it: Arduino-wolfSSL 5.7.2 (the version
# platformio.ini pins), its user_settings.h, the -D flags of platformio.ini's [base] section
# and the overrides scripts/patch_wolfssl.py appends. Only WOLFSSL_CLIENT_EXAMPLE is left out:
# it removes the server side, which the in-memory test server needs; client checks are the
# same. A flag added to platformio.ini reaches this test without editing it.
FetchContent_Declare(
  arduino_wolfssl
  GIT_REPOSITORY https://github.com/wolfSSL/Arduino-wolfSSL.git
  GIT_TAG 9ecc5e79bdcbcf49402a5d967bc232b4c39c0076  # tag 5.7.2
  GIT_SHALLOW FALSE
)
FetchContent_GetProperties(arduino_wolfssl)
if(NOT arduino_wolfssl_POPULATED)
  FetchContent_Populate(arduino_wolfssl)
endif()
set(DEVICE_WOLFSSL_SRC ${arduino_wolfssl_SOURCE_DIR}/src)

file(READ ${REPO_ROOT}/platformio.ini PLATFORMIO_INI)
string(REGEX MATCH "\\[base\\][^[]*" PLATFORMIO_BASE "${PLATFORMIO_INI}")
string(REGEX MATCHALL "\n[ \t]+-D((WOLFSSL|HAVE|WC|NO)_[A-Za-z0-9_]+)" DEVICE_WOLFSSL_FLAGS "${PLATFORMIO_BASE}")
set(DEVICE_WOLFSSL_DEFINES)
foreach(flag ${DEVICE_WOLFSSL_FLAGS})
  string(REGEX REPLACE "^[\n \t]+-D" "" define "${flag}")
  if(NOT define STREQUAL "WOLFSSL_CLIENT_EXAMPLE")
    list(APPEND DEVICE_WOLFSSL_DEFINES ${define})
  endif()
endforeach()
if(NOT "WOLFSSL_USER_SETTINGS" IN_LIST DEVICE_WOLFSSL_DEFINES OR NOT "WOLFSSL_TLS13" IN_LIST DEVICE_WOLFSSL_DEFINES)
  message(FATAL_ERROR "TlsTrustDeviceTest: could not read the wolfSSL flags of platformio.ini [base]")
endif()

# user_settings.h as scripts/patch_wolfssl.py leaves it.
file(READ ${REPO_ROOT}/scripts/patch_wolfssl.py PATCH_WOLFSSL)
string(FIND "${PATCH_WOLFSSL}" "OVERRIDES = f\"\"\"" OVERRIDES_AT)
string(SUBSTRING "${PATCH_WOLFSSL}" ${OVERRIDES_AT} -1 DEVICE_WOLFSSL_OVERRIDES)
string(LENGTH "OVERRIDES = f\"\"\"" OVERRIDES_HEADER)
string(SUBSTRING "${DEVICE_WOLFSSL_OVERRIDES}" ${OVERRIDES_HEADER} -1 DEVICE_WOLFSSL_OVERRIDES)
string(FIND "${DEVICE_WOLFSSL_OVERRIDES}" "\"\"\"" OVERRIDES_END)
string(SUBSTRING "${DEVICE_WOLFSSL_OVERRIDES}" 0 ${OVERRIDES_END} DEVICE_WOLFSSL_OVERRIDES)
string(REPLACE "{MARKER}" "/* overrides from scripts/patch_wolfssl.py */" DEVICE_WOLFSSL_OVERRIDES
               "${DEVICE_WOLFSSL_OVERRIDES}")
if(NOT DEVICE_WOLFSSL_OVERRIDES MATCHES "FP_MAX_BITS")
  message(FATAL_ERROR "TlsTrustDeviceTest: could not read the overrides of scripts/patch_wolfssl.py")
endif()
file(READ ${DEVICE_WOLFSSL_SRC}/user_settings.h DEVICE_USER_SETTINGS)
set(DEVICE_WOLFSSL_SETTINGS_DIR ${CMAKE_CURRENT_BINARY_DIR}/device_wolfssl)
file(WRITE ${DEVICE_WOLFSSL_SETTINGS_DIR}/user_settings.h "${DEVICE_USER_SETTINGS}\n${DEVICE_WOLFSSL_OVERRIDES}\n")

file(GLOB DEVICE_WOLFSSL_SOURCES ${DEVICE_WOLFSSL_SRC}/src/*.c ${DEVICE_WOLFSSL_SRC}/wolfcrypt/src/*.c)
add_library(device_wolfssl STATIC ${DEVICE_WOLFSSL_SOURCES})
target_include_directories(device_wolfssl BEFORE PUBLIC ${DEVICE_WOLFSSL_SETTINGS_DIR} ${DEVICE_WOLFSSL_SRC})
target_compile_definitions(device_wolfssl PUBLIC ${DEVICE_WOLFSSL_DEFINES})
# On the device the ESP-IDF headers declare gettimeofday(); a host C compiler (GCC 14) refuses
# the implicit declaration in tls13.c.
target_compile_options(device_wolfssl PRIVATE -w -include sys/time.h)
set_target_properties(device_wolfssl PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)  # as the firmware builds C

add_executable(TlsTrustDeviceTest TlsTrustTest.cpp ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
target_include_directories(TlsTrustDeviceTest PRIVATE ${REPO_ROOT}/lib/TlsTrust ${REPO_ROOT}/lib/Memory)
target_compile_definitions(TlsTrustDeviceTest PRIVATE TLS_TRUST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_link_libraries(TlsTrustDeviceTest PRIVATE device_wolfssl GTest::gtest_main)
gtest_discover_tests(TlsTrustDeviceTest TEST_PREFIX "device.")

# SecureClient as the firmware compiles it: the pinned SDK's SecureNet with the certificate
# trust patch (0006) applied at configure time, the device's wolfSSL, and host stubs for the
# Arduino surface and the TCP transport (secure_client_stubs/).
set(SECURE_NET_PATCH ${REPO_ROOT}/patches/freeink-sdk/0006-default-certificate-trust.patch)
set(SECURE_NET_TREE ${CMAKE_CURRENT_BINARY_DIR}/patched_sdk)
file(REMOVE_RECURSE ${SECURE_NET_TREE})
file(MAKE_DIRECTORY ${SECURE_NET_TREE})
execute_process(
  COMMAND sh -c "git -C '${REPO_ROOT}/freeink-sdk' archive HEAD libs/network/SecureNet | tar -x -C '${SECURE_NET_TREE}'"
  RESULT_VARIABLE SECURE_NET_EXPORT)
# A build folder inside the repository (CI: build/native) would make git apply treat the tree
# as a subfolder of the OrbitInk checkout and skip every path silently: stop git's search.
execute_process(COMMAND ${CMAKE_COMMAND} -E env GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}
                        git apply ${SECURE_NET_PATCH}
                WORKING_DIRECTORY ${SECURE_NET_TREE} RESULT_VARIABLE SECURE_NET_APPLY)
file(READ ${SECURE_NET_TREE}/libs/network/SecureNet/include/SecureClient.h SECURE_NET_HEADER)
if(NOT SECURE_NET_EXPORT EQUAL 0 OR NOT SECURE_NET_APPLY EQUAL 0 OR NOT SECURE_NET_HEADER MATCHES "setDefaultTrust")
  message(FATAL_ERROR "SecureClientDeviceTest: could not export the pinned SDK's SecureNet and apply ${SECURE_NET_PATCH}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SECURE_NET_PATCH})

add_executable(SecureClientDeviceTest SecureClientTest.cpp ${SECURE_NET_TREE}/libs/network/SecureNet/src/SecureClient.cpp
                                      ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
target_include_directories(SecureClientDeviceTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/secure_client_stubs
                           ${SECURE_NET_TREE}/libs/network/SecureNet/include ${REPO_ROOT}/lib/TlsTrust ${REPO_ROOT}/lib/Memory)
target_compile_definitions(SecureClientDeviceTest PRIVATE FREEINK_NET_WOLFSSL=1
                           TLS_TRUST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_link_libraries(SecureClientDeviceTest PRIVATE device_wolfssl GTest::gtest_main)
gtest_discover_tests(SecureClientDeviceTest TEST_PREFIX "device.")

# The same SecureClient against the system wolfSSL (5.9 on the CI runner, 5.6 on Ubuntu 24.04):
# compiles the branches the device's 5.7.2 leaves out, such as check_ip_address for a host
# given as an IP address on releases after 5.7.2.
add_executable(SecureClientHostTest SecureClientTest.cpp ${SECURE_NET_TREE}/libs/network/SecureNet/src/SecureClient.cpp
                                    ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
target_include_directories(SecureClientHostTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/secure_client_stubs
                           ${SECURE_NET_TREE}/libs/network/SecureNet/include ${REPO_ROOT}/lib/TlsTrust ${REPO_ROOT}/lib/Memory)
target_compile_definitions(SecureClientHostTest PRIVATE FREEINK_NET_WOLFSSL=1 SECURE_CLIENT_TEST_SYSTEM_WOLFSSL=1
                           TLS_TRUST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_compile_options(SecureClientHostTest PRIVATE -include wolfssl/options.h)
target_link_libraries(SecureClientHostTest PRIVATE PkgConfig::WOLFSSL GTest::gtest_main)
gtest_discover_tests(SecureClientHostTest TEST_PREFIX "host.")
