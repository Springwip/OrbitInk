add_executable(DiagnosticsTest DiagnosticsTest.cpp ${REPO_ROOT}/lib/Diagnostics/DiagnosticsText.cpp
                               ${REPO_ROOT}/lib/Diagnostics/PowerSummary.cpp)
target_include_directories(DiagnosticsTest PRIVATE ${REPO_ROOT}/lib/Diagnostics ${REPO_ROOT}/lib/SyncLog
                                                   ${REPO_ROOT}/lib/SettingsBackup)
target_link_libraries(DiagnosticsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(DiagnosticsTest)
