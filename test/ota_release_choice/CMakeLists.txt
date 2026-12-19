add_executable(OtaReleaseChoiceTest
  OtaReleaseChoiceTest.cpp
  ${REPO_ROOT}/src/network/OtaReleaseChoice.cpp
  ${REPO_ROOT}/src/network/FirmwareVersion.cpp
  ${REPO_ROOT}/lib/JsonParser/ReleaseJsonParser.cpp
  ${REPO_ROOT}/freeink-sdk/libs/network/JsonSax/src/StreamingJsonParser.cpp
)

target_include_directories(OtaReleaseChoiceTest PRIVATE
  ${REPO_ROOT}/freeink-sdk/libs/network/JsonSax/include
  ${REPO_ROOT}/lib/JsonParser
  ${REPO_ROOT}/src/network
)

target_compile_definitions(OtaReleaseChoiceTest PRIVATE
  PLATFORMIO_INI_PATH="${REPO_ROOT}/platformio.ini"
  OTA_UPDATER_SOURCE_PATH="${REPO_ROOT}/src/network/OtaUpdater.cpp"
)

target_link_libraries(OtaReleaseChoiceTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(OtaReleaseChoiceTest)
