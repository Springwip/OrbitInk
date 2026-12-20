add_executable(ReaderProgressKeeperTest
  ReaderProgressKeeperTest.cpp
)

target_include_directories(ReaderProgressKeeperTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/clock
  ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading
)

target_link_libraries(ReaderProgressKeeperTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReaderProgressKeeperTest)
