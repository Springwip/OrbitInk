set(SD_FONT_SDK ${CMAKE_CURRENT_SOURCE_DIR}/../../freeink-sdk/libs/font/FreeInkFont)
file(GLOB SD_FONT_SDK_SOURCES ${SD_FONT_SDK}/src/*.c ${SD_FONT_SDK}/src/*.cpp ${SD_FONT_SDK}/src/freetype/*.c)
add_executable(sd_card_font_intervals SdCardFontIntervalsTest.cpp
  ../../lib/EpdFont/SdCardFont.cpp ../../lib/EpdFont/SdCardFontManager.cpp
  ../../lib/EpdFont/EpdFontFamily.cpp ../../lib/EpdFont/EpdFont.cpp ../../lib/Utf8/Utf8.cpp
  ../../lib/ScalableFont/HalScalableFont.cpp ../../lib/TraceTiming/TraceTiming.cpp ${SD_FONT_SDK_SOURCES})
target_compile_features(sd_card_font_intervals PRIVATE cxx_std_20)
target_include_directories(sd_card_font_intervals PRIVATE stubs ../scalable_fonts/stubs ../../src ../../lib/EpdFont
  ../../lib/Memory ../../lib/MemoryBudget ../../lib/Utf8 ../../lib/ScalableFont ../../lib/TraceTiming
  ${SD_FONT_SDK}/include ${SD_FONT_SDK}/third_party/freetype/include ${SD_FONT_SDK}/third_party/stb)
target_compile_definitions(sd_card_font_intervals PRIVATE SIMULATOR=1
  FREEINK_FONT_ENABLE_AUTOHINT=1 FREEINK_FONT_ENABLE_NATIVE_HINTING=1 FREEINK_FONT_ENABLE_MONOCHROME=1 FREEINK_FONT_ENABLE_CFF=1)
target_compile_options(sd_card_font_intervals PRIVATE -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer)
target_link_options(sd_card_font_intervals PRIVATE -fsanitize=address,undefined)
add_test(NAME sd_card_font_intervals COMMAND sd_card_font_intervals)
