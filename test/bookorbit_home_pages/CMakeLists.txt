add_executable(BookOrbitHomePagesTest
  BookOrbitHomePagesTest.cpp
  ${REPO_ROOT}/src/BookOrbitHomePagesStore.cpp
)

target_include_directories(BookOrbitHomePagesTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/BookOrbitSync
)

target_link_libraries(BookOrbitHomePagesTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitHomePagesTest)
