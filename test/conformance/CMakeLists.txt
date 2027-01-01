# Expected values here come from outside OrbitInk: the EPUB and CSS specifications, or a
# reference implementation run by the make_*.py script next to the cases. Never regenerate
# them from OrbitInk's own output. Nothing is stubbed that takes part in the answer.
find_package(EXPAT REQUIRED)

add_executable(EpubConformanceTest
  EpubPackageConformanceTest.cpp
  CssConformanceTest.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/ContainerParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/ContentOpfParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/TocNavParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/parsers/TocNcxParser.cpp
  ${REPO_ROOT}/lib/Epub/Epub/htmlEntities.cpp
  ${REPO_ROOT}/lib/Epub/Epub/css/CssParser.cpp
  ${REPO_ROOT}/lib/FsHelpers/FsHelpers.cpp
  ${REPO_ROOT}/lib/FsHelpers/NaturalSort.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)

target_include_directories(EpubConformanceTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/test/chapter_html_slim_parser/stubs
  ${REPO_ROOT}/test/fs_helpers/stubs
  ${REPO_ROOT}/lib/Epub/Epub
  ${REPO_ROOT}/lib/Epub/Epub/css
  ${REPO_ROOT}/lib/Epub/Epub/parsers
  ${REPO_ROOT}/lib/XmlParserUtils
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Utf8
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/MemoryBudget
)

target_compile_definitions(EpubConformanceTest PRIVATE
  CONFORMANCE_CASES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/cases"
)

target_link_libraries(EpubConformanceTest PRIVATE crosspoint_test_common EXPAT::EXPAT GTest::gtest_main)
gtest_discover_tests(EpubConformanceTest)

add_executable(BidiConformanceTest
  BidiConformanceTest.cpp
  ${REPO_ROOT}/lib/MiniBidi/minibidi.c
  ${REPO_ROOT}/lib/MiniBidi/BidiUtils.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
)

target_include_directories(BidiConformanceTest PRIVATE
  ${REPO_ROOT}/test/minibidi_arabic/stubs
  ${REPO_ROOT}/lib/MiniBidi
  ${REPO_ROOT}/lib/Utf8
)

target_compile_definitions(BidiConformanceTest PRIVATE
  CONFORMANCE_CASES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/cases"
)

target_link_libraries(BidiConformanceTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BidiConformanceTest)

add_executable(DictionaryConformanceTest
  DictionaryConformanceTest.cpp
  ${REPO_ROOT}/lib/DictHtmlRenderer/DictHtmlRenderer.cpp
  ${REPO_ROOT}/lib/Epub/Epub/htmlEntities.cpp
)

target_include_directories(DictionaryConformanceTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/chapter_html_slim_parser/stubs
  ${REPO_ROOT}/lib/DictHtmlRenderer
  ${REPO_ROOT}/lib/Epub
)

target_compile_definitions(DictionaryConformanceTest PRIVATE
  CONFORMANCE_CASES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/cases"
)

target_link_libraries(DictionaryConformanceTest PRIVATE crosspoint_test_common EXPAT::EXPAT GTest::gtest_main)
gtest_discover_tests(DictionaryConformanceTest)
