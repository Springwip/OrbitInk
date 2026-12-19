add_executable(SynopsisCacheTest
  SynopsisCacheTest.cpp
  ${REPO_ROOT}/src/SynopsisCache.cpp
  ${REPO_ROOT}/src/util/SynopsisText.cpp
)

target_include_directories(SynopsisCacheTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src
)

target_link_libraries(SynopsisCacheTest PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(SynopsisCacheTest)
