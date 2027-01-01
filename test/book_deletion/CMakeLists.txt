add_executable(BookDeletionTest BookDeletionTest.cpp
  ${REPO_ROOT}/src/util/BookDeletion.cpp
  ${REPO_ROOT}/src/BookmarkStore.cpp
  ${REPO_ROOT}/src/ClippingStore.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibraryBuilder.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibraryIndexFile.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibraryMetadataCache.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibrarySeriesOverrides.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibrarySort.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibraryFormat.cpp
  ${REPO_ROOT}/lib/LibraryIndex/LibraryText.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
  ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
  ${REPO_ROOT}/test/fork_stubs/WallClockUnset.cpp)
target_include_directories(BookDeletionTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/test/library_builder/stubs
  ${REPO_ROOT}/src ${REPO_ROOT}/lib/LibraryIndex ${REPO_ROOT}/lib/FsHelpers ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Utf8 ${REPO_ROOT}/lib/WallClock ${REPO_ROOT}/lib/uzlib/src)
target_compile_definitions(BookDeletionTest PRIVATE SIMULATOR)
target_link_libraries(BookDeletionTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookDeletionTest)
