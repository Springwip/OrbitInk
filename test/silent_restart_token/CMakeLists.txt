# SilentRestart.cpp: the RTC token a silent restart leaves for the next boot (T-BOOT).
add_executable(SilentRestartTokenTest SilentRestartTokenTest.cpp
  ${REPO_ROOT}/src/SilentRestart.cpp ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c)
target_include_directories(SilentRestartTokenTest PRIVATE ${REPO_ROOT}/src ${REPO_ROOT}/lib/uzlib/src)
target_link_libraries(SilentRestartTokenTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SilentRestartTokenTest)
