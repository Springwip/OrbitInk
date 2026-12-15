add_executable(HalCivilTimeTest HalCivilTimeTest.cpp)
target_include_directories(HalCivilTimeTest PRIVATE ${REPO_ROOT}/lib/hal ${REPO_ROOT}/lib/BookOrbitSync)
target_link_libraries(HalCivilTimeTest PRIVATE GTest::gtest_main)
gtest_discover_tests(HalCivilTimeTest)
