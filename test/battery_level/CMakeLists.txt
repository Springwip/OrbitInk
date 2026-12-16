add_executable(BatteryLevelTest BatteryLevelTest.cpp)
target_include_directories(BatteryLevelTest PRIVATE ${REPO_ROOT}/src/util)
target_link_libraries(BatteryLevelTest PRIVATE GTest::gtest_main)
gtest_discover_tests(BatteryLevelTest)
