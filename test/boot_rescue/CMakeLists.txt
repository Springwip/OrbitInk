add_executable(BootRescueTest BootRescueTest.cpp)
target_include_directories(BootRescueTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(BootRescueTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BootRescueTest)
