add_executable(BookOrbitPositionMinterTest
  BookOrbitPositionMinterTest.cpp
  ${REPO_ROOT}/src/activities/reader/BookOrbitPositionMinter.cpp
  ${REPO_ROOT}/lib/EpubPosition/ChapterXPathResolver.cpp
  ${REPO_ROOT}/lib/EpubPosition/HighlightPositionResolver.cpp
  ${REPO_ROOT}/lib/EpubPosition/ProgressMapper.cpp
  ${REPO_ROOT}/lib/Epub/Epub/htmlEntities.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
  ${REPO_ROOT}/lib/expat/xmlparse.c
  ${REPO_ROOT}/lib/expat/xmlrole.c
  ${REPO_ROOT}/lib/expat/xmltok.c
)

# The EPUB stub of the xpointer resolver tests serves each chapter from memory.
target_include_directories(BookOrbitPositionMinterTest PRIVATE
  ${REPO_ROOT}/test/koreader_xpath_resolver/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/activities/reader ${REPO_ROOT}/src/reading
  ${REPO_ROOT}/lib/BookOrbitSync
  ${REPO_ROOT}/lib/EpubPosition
  ${REPO_ROOT}/lib/KOReaderSync
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Utf8
  ${REPO_ROOT}/lib/XmlParserUtils
  ${REPO_ROOT}/lib/expat
)

target_compile_definitions(BookOrbitPositionMinterTest PRIVATE
  XML_CONTEXT_BYTES=0
  XML_GE=0
)

target_link_libraries(BookOrbitPositionMinterTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitPositionMinterTest)
