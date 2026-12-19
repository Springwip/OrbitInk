add_executable(BookOrbitBookStatesTest
  BookOrbitBookStatesTest.cpp
)

target_include_directories(BookOrbitBookStatesTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(BookOrbitBookStatesTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitBookStatesTest)
