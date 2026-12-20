add_executable(StatsStorageTest
 StatsStorageTest.cpp
 ${REPO_ROOT}/src/reading/GlobalReadingStats.cpp
 ${REPO_ROOT}/src/reading/StatsBackup.cpp
 ${REPO_ROOT}/src/util/StatsStorage.cpp
 ${REPO_ROOT}/src/reading/StatsCounterId.cpp
 ${REPO_ROOT}/src/reading/BookReadingStats.cpp
 ${REPO_ROOT}/src/reading/DailyReadingStats.cpp
 ${REPO_ROOT}/src/reading/ReadingSessionJournal.cpp
 ${REPO_ROOT}/src/reading/ReadingStatsUtils.cpp
 ${REPO_ROOT}/test/fork_stubs/ReadingDailyMinutesReset.cpp
 ${REPO_ROOT}/src/sync/SyncFiles.cpp
 ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
)
target_include_directories(StatsStorageTest PRIVATE
 ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/test/reading_session_journal/stubs
 ${REPO_ROOT}/test/book_reading_stats_atomic/stubs
 ${REPO_ROOT}/test/daily_reading_stats/stubs ${REPO_ROOT}/test/sync_files/stubs
 ${REPO_ROOT}/lib/uzlib/src ${REPO_ROOT}/src ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading)
target_compile_definitions(StatsStorageTest PRIVATE SIMULATOR STATS_STORAGE_TEST DAILY_READING_STATS_TEST)
target_link_libraries(StatsStorageTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(StatsStorageTest)
