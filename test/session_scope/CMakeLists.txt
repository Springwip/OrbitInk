add_executable(SessionScopeTest
  SessionScopeTest.cpp
)
target_include_directories(SessionScopeTest PRIVATE ${REPO_ROOT}/src/network)
target_link_libraries(SessionScopeTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SessionScopeTest)
