add_executable(ChapterGroupEstimateTest
  ChapterGroupEstimateTest.cpp
  ${REPO_ROOT}/src/activities/reader/ChapterGroupEstimate.cpp
)

target_include_directories(ChapterGroupEstimateTest PRIVATE
  ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading
  ${REPO_ROOT}/lib/Epub
)

target_link_libraries(ChapterGroupEstimateTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ChapterGroupEstimateTest)
