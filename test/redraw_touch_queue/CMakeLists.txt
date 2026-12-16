add_executable(RedrawTouchQueueTest RedrawTouchQueueTest.cpp)
target_include_directories(RedrawTouchQueueTest PRIVATE
  ${REPO_ROOT}/src/components
  ${REPO_ROOT}/freeink-sdk/libs/ui/FreeInkUI/include)
target_link_libraries(RedrawTouchQueueTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(RedrawTouchQueueTest)
