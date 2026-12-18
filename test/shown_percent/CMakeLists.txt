add_executable(ShownPercentTest
  ShownPercentTest.cpp
)
target_include_directories(ShownPercentTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(ShownPercentTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ShownPercentTest)
