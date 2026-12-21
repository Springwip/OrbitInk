# The JPEG book-image path end to end on the host: the real JPEGDEC, the patched SDK
# progressive decoder and tone mapper, the converter and its PXC stream, over the
# memory-policy fakes (heap pools, storage).
add_executable(JpegMappedDecodeTest JpegMappedDecodeTest.cpp
  ${REPO_ROOT}/lib/Epub/Epub/converters/JpegToFramebufferConverter.cpp
  ${REPO_ROOT}/lib/Epub/Epub/converters/ImageToFramebufferDecoder.cpp
  ${SDK_PROGRESSIVE_JPEG_DIR}/src/ProgressiveJpeg.cpp
  ${SDK_IMAGE_TONE_MAPPER_DIR}/src/ImageToneMapper.cpp)
# The real JPEGDEC header first: the memory-policy stub folder has a fake one.
target_include_directories(JpegMappedDecodeTest BEFORE PRIVATE
  $<TARGET_PROPERTY:jpegdec_host,INTERFACE_INCLUDE_DIRECTORIES>)
target_include_directories(JpegMappedDecodeTest PRIVATE ../memory_policy/jpeg_decoder_stubs ../memory_policy/stubs
  ${REPO_ROOT}/lib/Epub/Epub/converters ${REPO_ROOT}/lib/Epub ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/MemoryBudget ${REPO_ROOT}/lib/GfxRenderer
  ${SDK_PROGRESSIVE_JPEG_DIR}/include ${SDK_IMAGE_TONE_MAPPER_DIR}/include)
target_compile_definitions(JpegMappedDecodeTest PRIVATE ARDUINO_ARCH_ESP32=1 ORBITINK_MEMORY_TEST=1
  PJ_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../progressive_jpeg/fixtures")
target_link_libraries(JpegMappedDecodeTest PRIVATE crosspoint_test_common GTest::gtest_main jpegdec_host)
# No UBSAN_OPTIONS of its own: the real JPEGDEC needs test/sanitizers/ubsan.supp, which the
# sanitizer CI job passes in the environment.
gtest_discover_tests(JpegMappedDecodeTest)
