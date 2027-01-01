add_executable(BookOrbitReferenceValuesTest
  BookOrbitReferenceValuesTest.cpp
  ${REPO_ROOT}/lib/BookOrbitSync/BookOrbitAnnotations.cpp
  ${REPO_ROOT}/lib/ClockZone/ClockZone.cpp
  ${REPO_ROOT}/lib/KOReaderSync/KOReaderDocumentId.cpp
)

target_include_directories(BookOrbitReferenceValuesTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/lib/BookOrbitSync
  ${REPO_ROOT}/lib/ClockZone
  ${REPO_ROOT}/lib/KOReaderSync
  ${REPO_ROOT}/src
)

target_link_libraries(BookOrbitReferenceValuesTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitReferenceValuesTest)
