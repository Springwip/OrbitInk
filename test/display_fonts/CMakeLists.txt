add_executable(DisplayFontsTest
  DisplayFontsTest.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFont.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFontFamily.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)
target_include_directories(DisplayFontsTest PRIVATE
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/Utf8
)
target_link_libraries(DisplayFontsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DisplayFontsTest)
