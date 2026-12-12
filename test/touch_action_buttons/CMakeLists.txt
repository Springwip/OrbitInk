add_executable(TouchActionButtonsTest
  TouchActionButtonsTest.cpp
  ${REPO_ROOT}/src/components/TouchActionButtons.cpp
)
target_include_directories(TouchActionButtonsTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src/components
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/src
  ${REPO_ROOT}/include
)
target_link_libraries(TouchActionButtonsTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(TouchActionButtonsTest)

# TouchActionButtons.h pulls BaseTheme.h, which checks the app capability
# macros; this host test models a touch build.
target_compile_definitions(TouchActionButtonsTest PRIVATE
  SIMULATOR CROSSINK_APP_CAP_TOUCH=1 CROSSINK_APP_CAP_USB_DRIVE=0
)
