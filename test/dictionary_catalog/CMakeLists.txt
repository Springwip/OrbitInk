FetchContent_Declare(
  arduinojson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.2
)
FetchContent_MakeAvailable(arduinojson)

add_executable(DictionaryCatalogTest DictionaryCatalogTest.cpp)
target_include_directories(DictionaryCatalogTest PRIVATE ${REPO_ROOT}/src/util ${arduinojson_SOURCE_DIR}/src)
target_link_libraries(DictionaryCatalogTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DictionaryCatalogTest)
