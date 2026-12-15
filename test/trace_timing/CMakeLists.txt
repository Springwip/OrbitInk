add_executable(TraceTimingTest
  TraceTimingTest.cpp
  ${REPO_ROOT}/lib/TraceTiming/TraceTiming.cpp
)
target_include_directories(TraceTimingTest PRIVATE ${REPO_ROOT}/lib/TraceTiming)
target_link_libraries(TraceTimingTest PRIVATE GTest::gtest_main)
gtest_discover_tests(TraceTimingTest)
