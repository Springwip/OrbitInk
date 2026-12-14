add_executable(StatsPeriodTest
  StatsPeriodTest.cpp
)

target_include_directories(StatsPeriodTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(StatsPeriodTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(StatsPeriodTest)
