# Adapted from CrossInk BookOrbit 3cfc62c (Alexis Gosez, MIT): the Home's reading window
# on a clock that went back to 2000.
add_executable(BookOrbitHomeReadingDataTest
  BookOrbitHomeReadingDataTest.cpp
  ${REPO_ROOT}/src/components/themes/bookorbit/BookOrbitHomeReadingData.cpp
  ${REPO_ROOT}/src/reading/ReadingDailyMinutes.cpp
  ${REPO_ROOT}/src/reading/ReadingStatsUtils.cpp
)

target_include_directories(BookOrbitHomeReadingDataTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/reading_daily_minutes/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading
  ${REPO_ROOT}/lib/BookOrbitSync
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/freeink-sdk/libs/assets/Icons/include
)

target_link_libraries(BookOrbitHomeReadingDataTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitHomeReadingDataTest)
