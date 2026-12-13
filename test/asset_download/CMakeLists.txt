cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(asset_download_tests LANGUAGES CXX)
  set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
  enable_testing()
endif()
find_package(OpenSSL REQUIRED)
add_executable(AssetDownloadTest AssetDownloadTest.cpp
  ${REPO_ROOT}/src/network/AssetDownloadService.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp)
target_compile_definitions(AssetDownloadTest PRIVATE SIMULATOR)
target_include_directories(AssetDownloadTest PRIVATE stubs ${REPO_ROOT}/src/network ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/lib/AssetCatalog ${REPO_ROOT}/lib/Memory)
target_compile_features(AssetDownloadTest PRIVATE cxx_std_20)
target_compile_options(AssetDownloadTest PRIVATE -Wall -Wextra -Werror -Wno-deprecated-declarations -UNDEBUG)
target_link_libraries(AssetDownloadTest PRIVATE OpenSSL::Crypto)
add_test(NAME AssetDownloadTest COMMAND AssetDownloadTest)
