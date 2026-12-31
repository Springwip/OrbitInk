# The same suite twice: once reading the page LUTs from the file on every load
# (boards without PSRAM), once with the finalized section's page table cached
# (PSRAM boards; the host build backs it with the ordinary heap).
foreach(target SectionPersistenceTest SectionPersistencePageTableTest)
  add_executable(${target}
    SectionPersistenceTest.cpp
    EpubProgressPersistenceTest.cpp
    EpubProgressTwoHomesTest.cpp
    BookContentIdStub.cpp
    SectionPersistenceLinkStubs.cpp
    ${REPO_ROOT}/lib/Epub/Epub/Section.cpp
    ${REPO_ROOT}/lib/Epub/Epub/css/CssParser.cpp
    ${REPO_ROOT}/lib/TraceTiming/TraceTiming.cpp
  )

  target_include_directories(${target} PRIVATE
    ${REPO_ROOT}/src
    ${REPO_ROOT}/lib/InflateReader
    ${REPO_ROOT}/lib/uzlib/src
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${REPO_ROOT}/lib
    ${REPO_ROOT}/lib/Epub
    ${REPO_ROOT}/lib/Epub/Epub
    ${REPO_ROOT}/lib/Epub/Epub/parsers
    ${REPO_ROOT}/lib/Epub/Epub/css
    ${REPO_ROOT}/lib/EpdFont
    ${REPO_ROOT}/lib/Memory
    ${REPO_ROOT}/lib/ZipFile
    ${REPO_ROOT}/lib/MemoryBudget
    ${REPO_ROOT}/lib/Serialization
    ${REPO_ROOT}/lib/TraceTiming
    ${REPO_ROOT}/lib/Utf8
    ${REPO_ROOT}/lib/XmlParserUtils
  )

  target_link_libraries(${target} PRIVATE
    crosspoint_test_common
    GTest::gtest_main
    expat
  )
endforeach()

target_compile_definitions(SectionPersistencePageTableTest PRIVATE ORBITINK_SECTION_PAGE_TABLE_HOST_TEST=1)
gtest_discover_tests(SectionPersistenceTest)
gtest_discover_tests(SectionPersistencePageTableTest TEST_PREFIX "PageTable.")
