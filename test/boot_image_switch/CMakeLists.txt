add_executable(BootImageSwitchTest
  BootImageSwitchTest.cpp
)
target_include_directories(BootImageSwitchTest PRIVATE ${REPO_ROOT}/src/network)
target_link_libraries(BootImageSwitchTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BootImageSwitchTest)
