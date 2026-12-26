FetchContent_Declare(
  arduinojson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.2
)
FetchContent_MakeAvailable(arduinojson)

add_executable(DownloadCatalogTest DownloadCatalogTest.cpp)
target_include_directories(DownloadCatalogTest PRIVATE ${REPO_ROOT}/src/util ${arduinojson_SOURCE_DIR}/src)
target_link_libraries(DownloadCatalogTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DownloadCatalogTest)
