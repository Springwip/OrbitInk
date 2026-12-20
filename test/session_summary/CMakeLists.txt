add_executable(SessionSummaryTest
  SessionSummaryTest.cpp
  ${REPO_ROOT}/src/reading/SessionSummary.cpp
)
target_include_directories(SessionSummaryTest PRIVATE ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading)
target_link_libraries(SessionSummaryTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SessionSummaryTest)
