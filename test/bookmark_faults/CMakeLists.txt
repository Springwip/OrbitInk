# Bookmarks (BookmarkStore) on the fault-injecting card (test/support/fault_storage).
add_executable(BookmarkFaultsTest BookmarkFaultsTest.cpp
  ${REPO_ROOT}/src/BookmarkStore.cpp ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
  ${REPO_ROOT}/test/fork_stubs/BookContentIdUnavailable.cpp ${REPO_ROOT}/test/fork_stubs/WallClockUnset.cpp)
target_include_directories(BookmarkFaultsTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/test/bookmark_store/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/Memory ${REPO_ROOT}/lib/Serialization ${REPO_ROOT}/lib/uzlib/src ${REPO_ROOT}/lib/Utf8
  ${REPO_ROOT}/lib/WallClock)
target_link_libraries(BookmarkFaultsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookmarkFaultsTest)
