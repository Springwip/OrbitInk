add_executable(StorageMigrationTest
  StorageMigrationTest.cpp
  ${REPO_ROOT}/lib/StorageMigration/StorageMigration.cpp
)
target_include_directories(StorageMigrationTest PRIVATE ${REPO_ROOT}/lib/StorageMigration)
target_link_libraries(StorageMigrationTest PRIVATE GTest::gtest_main)
gtest_discover_tests(StorageMigrationTest)
