add_executable(BookSourceIdentityTest BookSourceIdentityTest.cpp)
target_include_directories(BookSourceIdentityTest PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/test/book_reading_stats_atomic/stubs
  ${REPO_ROOT}/src/util
)
target_link_libraries(BookSourceIdentityTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookSourceIdentityTest)
