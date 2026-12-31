add_executable(HomeKeyTapsTest HomeKeyTapsTest.cpp)
target_include_directories(HomeKeyTapsTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(HomeKeyTapsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(HomeKeyTapsTest)
