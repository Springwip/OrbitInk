add_executable(BookUpdateMigrationTest BookUpdateMigrationTest.cpp ${REPO_ROOT}/src/util/BookUpdateMigration.cpp)
target_include_directories(BookUpdateMigrationTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/test/library_builder/stubs
  ${REPO_ROOT}/src ${REPO_ROOT}/lib/Serialization)
target_link_libraries(BookUpdateMigrationTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookUpdateMigrationTest)
