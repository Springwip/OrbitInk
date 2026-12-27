find_package(OpenSSL REQUIRED)  # the test server

# The Mbed TLS release inside each device's ESP-IDF. Both versions name their CMake targets
# alike, so each is built as a project of its own.
include(ExternalProject)
function(add_tls_trust_test device version sha256)
  set(prefix ${CMAKE_CURRENT_BINARY_DIR}/mbedtls-${version})
  if(version VERSION_LESS 4)
    set(crypto mbedcrypto)
  else()
    set(crypto tfpsacrypto)
  endif()
  set(libraries)
  foreach(name mbedtls mbedx509 ${crypto})
    list(APPEND libraries ${prefix}/lib/lib${name}.a)
  endforeach()
  ExternalProject_Add(mbedtls_${device}
    URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${version}/mbedtls-${version}.tar.bz2
    URL_HASH SHA256=${sha256}
    DOWNLOAD_NO_PROGRESS ON
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    PREFIX ${prefix}
    CMAKE_ARGS -DCMAKE_INSTALL_PREFIX=${prefix} -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_BUILD_TYPE=Release
               -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF
               -DMBEDTLS_USER_CONFIG_FILE=${CMAKE_CURRENT_SOURCE_DIR}/mbedtls_user_config.h
    BUILD_BYPRODUCTS ${libraries})

  set(test TlsTrust_${device}_Test)
  add_executable(${test} TlsTrustTest.cpp ${SDK_SECURE_NET_DIR}/src/SecureClient.cpp ${SDK_SECURE_NET_DIR}/src/SecureClientMbedtls.cpp
                         ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
  add_dependencies(${test} mbedtls_${device})
  target_include_directories(${test} BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${prefix}/include
                             ${SDK_SECURE_NET_DIR}/include ${REPO_ROOT}/lib/TlsTrust ${REPO_ROOT}/lib/Memory)
  target_compile_definitions(${test} PRIVATE FREEINK_NET_MBEDTLS=1
                             MBEDTLS_USER_CONFIG_FILE="${CMAKE_CURRENT_SOURCE_DIR}/mbedtls_user_config.h"
                             TLS_TRUST_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
  target_link_libraries(${test} PRIVATE ${libraries} OpenSSL::SSL GTest::gtest_main)
  gtest_discover_tests(${test} TEST_PREFIX "${device}.")

  # The same library also checks the signature of the asset catalogues.
  set(test AssetCatalogSignature_${device}_Test)
  add_executable(${test} ../asset_catalog_signature/AssetCatalogSignatureTest.cpp
                         ${REPO_ROOT}/src/network/AssetCatalogSignature.cpp)
  add_dependencies(${test} mbedtls_${device})
  if(version VERSION_GREATER_EQUAL 4)
    target_include_directories(${test} PRIVATE ${REPO_ROOT}/compat/idf6)  # as in platformio.ini
  endif()
  target_include_directories(${test} BEFORE PRIVATE ${prefix}/include ${REPO_ROOT}/src/network
                             ${REPO_ROOT}/lib/AssetCatalog ${REPO_ROOT}/lib/Memory)
  target_link_libraries(${test} PRIVATE ${libraries} OpenSSL::Crypto GTest::gtest_main)
  gtest_discover_tests(${test} TEST_PREFIX "${device}.")
endfunction()

add_tls_trust_test(a4 3.6.6 8fb65fae8dcae5840f793c0a334860a411f884cc537ea290ce1c52bb64ca007a)
add_tls_trust_test(metalio 4.1.1 3359a349e23db3d5536fcee032ae7b2ecbfc08972fab643089b5cbf2a375c98c)
