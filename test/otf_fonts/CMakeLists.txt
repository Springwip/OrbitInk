# Integration uses the real adapter and pinned SDK, with only storage/RTOS host shims.
set(OTF_SDK ${CMAKE_CURRENT_SOURCE_DIR}/../../freeink-sdk/libs/font/FreeInkFont)
file(GLOB OTF_SOURCES ${OTF_SDK}/src/*.c ${OTF_SDK}/src/*.cpp ${OTF_SDK}/src/freetype/*.c)
add_executable(otf_scalable OtfFontTest.cpp ../../src/FontFileValidation.cpp
  ../../lib/EpdFont/SdCardFontRegistry.cpp ../../lib/ScalableFont/HalScalableFont.cpp
  ../../lib/TraceTiming/TraceTiming.cpp ${OTF_SOURCES})
target_compile_features(otf_scalable PRIVATE cxx_std_20)
target_compile_options(otf_scalable PRIVATE -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(otf_scalable PRIVATE -fsanitize=address,undefined)
target_include_directories(otf_scalable PRIVATE stubs ../../lib/ScalableFont ../../lib/TraceTiming
  ../scalable_fonts/stubs ../../lib/EpdFont ../../lib/Memory ../../src
  ${OTF_SDK}/include ${OTF_SDK}/third_party/freetype/include ${OTF_SDK}/third_party/stb)
target_compile_definitions(otf_scalable PRIVATE SIMULATOR=1
  FREEINK_FONT_ENABLE_AUTOHINT=1 FREEINK_FONT_ENABLE_NATIVE_HINTING=1 FREEINK_FONT_ENABLE_MONOCHROME=1 FREEINK_FONT_ENABLE_CFF=1)
add_test(NAME otf_scalable COMMAND otf_scalable ${CMAKE_CURRENT_SOURCE_DIR}/../..
  ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/FontAwesome.otf)

find_program(OTF_NODE node)
if(OTF_NODE)
  add_test(NAME otf_web_filter COMMAND ${OTF_NODE}
    ${CMAKE_CURRENT_SOURCE_DIR}/WebFontFilterTest.js ${CMAKE_CURRENT_SOURCE_DIR}/../../web/pages/fonts.js)
endif()
