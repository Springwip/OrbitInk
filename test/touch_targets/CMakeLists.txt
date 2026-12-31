add_executable(TouchTargetsTest
  TouchTargetsTest.cpp
  ${REPO_ROOT}/src/components/TouchRegistry.cpp
)
target_include_directories(TouchTargetsTest PRIVATE
  ${REPO_ROOT}/test/book_key/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/include
  ${REPO_ROOT}/lib/EpdFont
)
target_compile_definitions(TouchTargetsTest PRIVATE SIMULATOR ORBITINK_APP_CAP_USB_DRIVE=0)
target_link_libraries(TouchTargetsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(TouchTargetsTest)
