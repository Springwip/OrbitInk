add_executable(ReadingResetTest
  ReadingResetTest.cpp
)

target_include_directories(ReadingResetTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(ReadingResetTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReadingResetTest)
