# Reading progress (EpubReaderUtils::saveProgress / loadProgress, two in-place slots) on the
# fault-injecting card (test/support/fault_storage).
add_executable(ProgressFaultsTest ProgressFaultsTest.cpp ${REPO_ROOT}/test/fork_stubs/BookContentIdUnavailable.cpp)
target_include_directories(ProgressFaultsTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/test/progress_slots/stubs
  ${REPO_ROOT}/test/book_reading_stats_atomic/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading
)
target_link_libraries(ProgressFaultsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ProgressFaultsTest)
