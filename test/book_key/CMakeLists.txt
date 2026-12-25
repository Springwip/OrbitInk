# lib/Epub/BookKey.cpp on the fault-injecting card (test/support/fault_storage).
add_executable(BookKeyTest BookKeyTest.cpp ${REPO_ROOT}/lib/Epub/BookKey.cpp)
target_include_directories(BookKeyTest BEFORE PRIVATE
  ${REPO_ROOT}/test/support/fault_storage
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/Epub)
target_link_libraries(BookKeyTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookKeyTest)
