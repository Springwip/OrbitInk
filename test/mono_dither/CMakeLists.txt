add_executable(MonoDitherTest MonoDitherTest.cpp
  ${REPO_ROOT}/lib/GfxRenderer/Bitmap.cpp
  ${REPO_ROOT}/lib/GfxRenderer/BitmapHelpers.cpp)
target_include_directories(MonoDitherTest PRIVATE
  ${REPO_ROOT}/test/bitmap_resample/stubs
  ${REPO_ROOT}/test/gif_support/stubs
  ${REPO_ROOT}/lib/GfxRenderer
  ${REPO_ROOT}/lib/Memory)
target_link_libraries(MonoDitherTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(MonoDitherTest)
