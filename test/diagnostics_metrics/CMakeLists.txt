add_executable(DiagnosticsMetricsTest MetricsTest.cpp CardWritesTest.cpp
  ${REPO_ROOT}/lib/DiagnosticsMetrics/DiagnosticsMetrics.cpp ${REPO_ROOT}/lib/DiagnosticsMetrics/CardWrites.cpp)
target_include_directories(DiagnosticsMetricsTest PRIVATE ${REPO_ROOT}/lib/DiagnosticsMetrics ${REPO_ROOT}/lib/StoragePaths)
target_link_libraries(DiagnosticsMetricsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DiagnosticsMetricsTest)
