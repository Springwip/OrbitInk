# clippings/ClippingPageLocator.h with page, section and store fakes (header-only templates).
add_executable(ClippingPageLocatorTest ClippingPageLocatorTest.cpp)
target_include_directories(ClippingPageLocatorTest PRIVATE
  ${REPO_ROOT}/test/clipping_store/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Utf8)
target_link_libraries(ClippingPageLocatorTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ClippingPageLocatorTest)
