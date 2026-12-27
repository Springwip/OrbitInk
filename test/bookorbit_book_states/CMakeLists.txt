add_executable(BookOrbitBookStatesTest
  BookOrbitBookStatesTest.cpp
)

target_include_directories(BookOrbitBookStatesTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(BookOrbitBookStatesTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitBookStatesTest)

# The records file, on the fault-injecting card (test/support/fault_storage).
add_executable(BookOrbitBookStatesStoreTest
  BookOrbitBookStatesStoreTest.cpp
  ${REPO_ROOT}/src/BookOrbitBookStates.cpp
  ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
)
target_include_directories(BookOrbitBookStatesStoreTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/test/legacy_store_migration/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/uzlib/src
)
target_link_libraries(BookOrbitBookStatesStoreTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookOrbitBookStatesStoreTest)
