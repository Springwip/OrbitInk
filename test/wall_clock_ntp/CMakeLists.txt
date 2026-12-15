add_executable(WallClockNtpTest WallClockNtpTest.cpp)
target_include_directories(WallClockNtpTest PRIVATE ${REPO_ROOT}/lib/WallClock)
target_link_libraries(WallClockNtpTest PRIVATE GTest::gtest_main)
gtest_discover_tests(WallClockNtpTest)
