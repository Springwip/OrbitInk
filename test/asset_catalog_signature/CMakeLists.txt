find_package(OpenSSL REQUIRED)

# The simulator's verification, with the smoke test's ORBITINK_SIM_ASSET_CATALOG_KEY. The
# readers' own, through Mbed TLS, is built by ../tls_trust.
add_executable(AssetCatalogSignatureTest AssetCatalogSignatureTest.cpp
  ${REPO_ROOT}/src/network/AssetCatalogSignature.cpp)
target_include_directories(AssetCatalogSignatureTest PRIVATE
  ${REPO_ROOT}/test/asset_download/stubs ${REPO_ROOT}/src/network ${REPO_ROOT}/lib/AssetCatalog ${REPO_ROOT}/lib/Memory)
target_compile_definitions(AssetCatalogSignatureTest PRIVATE SIMULATOR)
target_link_libraries(AssetCatalogSignatureTest PRIVATE OpenSSL::Crypto GTest::gtest_main)
gtest_discover_tests(AssetCatalogSignatureTest)
