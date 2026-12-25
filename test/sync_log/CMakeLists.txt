add_executable(SyncLogTest SyncLogTest.cpp ${REPO_ROOT}/lib/SyncLog/SyncLog.cpp)
target_include_directories(SyncLogTest PRIVATE stubs ${REPO_ROOT}/lib/SyncLog ${REPO_ROOT}/lib/Memory)
target_link_libraries(SyncLogTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncLogTest)
