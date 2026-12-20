add_executable(BookOrbitSyncPersistenceTest
  BookOrbitSyncPersistenceTest.cpp
  ${REPO_ROOT}/lib/BookOrbitSync/BookOrbitStatsQueue.cpp
  ${REPO_ROOT}/src/reading/BookOrbitSyncMarkerFile.cpp
  ${REPO_ROOT}/src/activities/reader/bookorbit/BookOrbitStatsUpload.cpp
)

target_include_directories(BookOrbitSyncPersistenceTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/BookOrbitSync
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/activities/reader/bookorbit ${REPO_ROOT}/src/reading
)

target_link_libraries(BookOrbitSyncPersistenceTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitSyncPersistenceTest)
