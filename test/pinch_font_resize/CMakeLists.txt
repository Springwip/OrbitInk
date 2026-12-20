add_executable(PinchFontResizeTest
  PinchFontResizeTest.cpp
)

target_include_directories(PinchFontResizeTest PRIVATE
  ${REPO_ROOT}
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/EpdFont
)

target_link_libraries(PinchFontResizeTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(PinchFontResizeTest)
