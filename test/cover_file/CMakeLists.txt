add_executable(CoverFileTest CoverFileTest.cpp)
target_include_directories(CoverFileTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/test/book_reading_stats_atomic/stubs
  ${REPO_ROOT}/lib/FsHelpers)
target_link_libraries(CoverFileTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(CoverFileTest)
