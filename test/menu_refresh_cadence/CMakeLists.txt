add_executable(MenuRefreshCadenceTest MenuRefreshCadenceTest.cpp)
target_include_directories(MenuRefreshCadenceTest PRIVATE ../epub_grayscale/raster_stubs ${REPO_ROOT}/src/activities
  ${REPO_ROOT}/freeink-sdk/libs/display/FreeInkDisplay/include)
target_link_libraries(MenuRefreshCadenceTest PRIVATE GTest::gtest_main)
gtest_discover_tests(MenuRefreshCadenceTest)
