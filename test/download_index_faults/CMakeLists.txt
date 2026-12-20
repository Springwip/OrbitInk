# The BookOrbit download index (src/BookOrbitDownloadIndex.cpp) on the fault-injecting card
# (test/support/fault_storage).
add_executable(DownloadIndexFaultsTest DownloadIndexFaultsTest.cpp ${REPO_ROOT}/src/BookOrbitDownloadIndex.cpp)
target_include_directories(DownloadIndexFaultsTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/test/bookorbit_download_index/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Serialization)
target_link_libraries(DownloadIndexFaultsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DownloadIndexFaultsTest)
