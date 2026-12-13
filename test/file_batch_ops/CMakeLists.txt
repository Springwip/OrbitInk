add_executable(FileBatchOpsTest
  FileBatchOpsTest.cpp
  ${REPO_ROOT}/src/util/FileBatchOps.cpp
)

# The Library builder's storage fake: an in-memory card with FAT-like rmdir.
target_include_directories(FileBatchOpsTest PRIVATE
  ${REPO_ROOT}/test/library_builder/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/LibraryIndex
)

target_link_libraries(FileBatchOpsTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(FileBatchOpsTest)
