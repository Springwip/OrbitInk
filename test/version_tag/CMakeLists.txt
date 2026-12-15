add_executable(VersionTagScannerTest
  VersionTagScannerTest.cpp
  ${REPO_ROOT}/src/network/FirmwareVersionTag.cpp
)

target_include_directories(VersionTagScannerTest PRIVATE
  ${REPO_ROOT}/src
)

target_link_libraries(VersionTagScannerTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(VersionTagScannerTest)
