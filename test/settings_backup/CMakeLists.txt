add_executable(SettingsBackupTest SettingsBackupTest.cpp ${REPO_ROOT}/src/util/SettingsBackup.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp)
target_include_directories(SettingsBackupTest PRIVATE
  stubs
  ${REPO_ROOT}/test/library_builder/stubs
  ${REPO_ROOT}/src/util
  ${REPO_ROOT}/lib/SettingsBackup
  ${REPO_ROOT}/lib/StoragePaths
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/AppVersion)
target_link_libraries(SettingsBackupTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SettingsBackupTest)
