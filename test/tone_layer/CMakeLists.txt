add_executable(ToneLayerTest
  ToneLayerTest.cpp
  ${REPO_ROOT}/lib/GfxRenderer/ToneLayer.cpp
)
target_compile_definitions(ToneLayerTest PRIVATE SIMULATOR)
target_include_directories(ToneLayerTest PRIVATE
  ${REPO_ROOT}/lib/GfxRenderer
  ${REPO_ROOT}/lib/Memory
)
target_link_libraries(ToneLayerTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ToneLayerTest)
