# Migrations of the old binary stores (state.bin, recent.bin, wifi.bin) on the
# fault-injecting card (test/support/fault_storage).
add_executable(LegacyStoreMigrationTest
  LegacyStoreMigrationTest.cpp
  ${REPO_ROOT}/src/CrossPointState.cpp
  ${REPO_ROOT}/src/RecentBooksStore.cpp
  ${REPO_ROOT}/src/WifiCredentialStore.cpp
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp
  ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
)
target_include_directories(LegacyStoreMigrationTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/uzlib/src
)
target_link_libraries(LegacyStoreMigrationTest PRIVATE crosspoint_test_common GTest::gtest_main ArduinoJson)
gtest_discover_tests(LegacyStoreMigrationTest)
