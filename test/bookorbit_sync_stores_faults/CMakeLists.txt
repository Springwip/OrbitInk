# The BookOrbit highlight and bookmark position stores (lib/BookOrbitSync) on the
# fault-injecting card (test/support/fault_storage).
set(BOOKORBIT_SYNC_STORE_SOURCES
  ${REPO_ROOT}/lib/BookOrbitSync/BookOrbitAnnotationStore.cpp
  ${REPO_ROOT}/lib/BookOrbitSync/BookOrbitBookmarkStore.cpp
  ${REPO_ROOT}/lib/BookOrbitSync/BookOrbitRecordFile.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp)
add_executable(BookOrbitSyncStoresFaultsTest BookOrbitSyncStoresFaultsTest.cpp ${BOOKORBIT_SYNC_STORE_SOURCES})
target_include_directories(BookOrbitSyncStoresFaultsTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/BookOrbitSync
  ${REPO_ROOT}/lib/Serialization)
target_link_libraries(BookOrbitSyncStoresFaultsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookOrbitSyncStoresFaultsTest)
