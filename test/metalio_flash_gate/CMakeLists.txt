# Internal flash writes of the Metalio E-Ink 4 Plus, held back while a waveform is clocked out.
add_executable(MetalioFlashGateTest MetalioFlashGateTest.cpp ${REPO_ROOT}/src/platform/metalio/FlashGate.cpp)
target_include_directories(MetalioFlashGateTest PRIVATE stubs)
target_compile_definitions(MetalioFlashGateTest PRIVATE ORBITINK_DEVICE_METALIO_EINK4PLUS=1)
target_link_libraries(MetalioFlashGateTest PRIVATE GTest::gtest_main)
gtest_discover_tests(MetalioFlashGateTest)
