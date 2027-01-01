add_executable(TxtReadContentTest
  TxtReadContentTest.cpp
  ${REPO_ROOT}/lib/Txt/Txt.cpp
)

target_include_directories(TxtReadContentTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/lib/Txt
  ${REPO_ROOT}/lib/GfxRenderer
)

target_link_libraries(TxtReadContentTest PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(TxtReadContentTest)

add_executable(TxtLineBreakTest TxtLineBreakTest.cpp)
target_include_directories(TxtLineBreakTest PRIVATE ${REPO_ROOT}/src/activities/reader)
target_link_libraries(TxtLineBreakTest PRIVATE GTest::gtest_main)
gtest_discover_tests(TxtLineBreakTest)
