add_executable(BookOrbitLibrarySyncTest
  BookOrbitLibrarySyncTest.cpp
)

target_include_directories(BookOrbitLibrarySyncTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(BookOrbitLibrarySyncTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitLibrarySyncTest)
