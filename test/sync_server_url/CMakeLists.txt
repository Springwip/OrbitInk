add_executable(SyncServerUrlTest SyncServerUrlTest.cpp)
target_include_directories(SyncServerUrlTest PRIVATE ${REPO_ROOT}/lib/KOReaderSync)
target_link_libraries(SyncServerUrlTest PRIVATE GTest::gtest_main)
gtest_discover_tests(SyncServerUrlTest)
