add_executable(VcomNvsTest VcomNvsTest.cpp)
target_include_directories(VcomNvsTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/lib/hal)
target_link_libraries(VcomNvsTest PRIVATE GTest::gtest_main)
gtest_discover_tests(VcomNvsTest)
