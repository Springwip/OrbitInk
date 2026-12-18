add_executable(ReadingStatusTest
  ReadingStatusTest.cpp
)
target_include_directories(ReadingStatusTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(ReadingStatusTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ReadingStatusTest)
