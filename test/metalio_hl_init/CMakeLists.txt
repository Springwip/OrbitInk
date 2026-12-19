# highlevel.c is C, built with assertions compiled out (NDEBUG) as a release build is, and its
# malloc/free routed to the counting allocator of EpdStubs.c.
add_library(MetalioEpdStubs STATIC EpdStubs.c)
target_include_directories(MetalioEpdStubs PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/EpdiyMetalio/src
)

add_library(MetalioHighlevel STATIC ${REPO_ROOT}/lib/EpdiyMetalio/src/highlevel.c)
target_link_libraries(MetalioHighlevel PUBLIC MetalioEpdStubs)
target_compile_definitions(MetalioHighlevel PRIVATE NDEBUG malloc=hl_malloc free=hl_free)

add_executable(MetalioHlInitTest MetalioHlInitTest.cpp)
target_link_libraries(MetalioHlInitTest PRIVATE MetalioHighlevel MetalioEpdStubs GTest::gtest_main)
gtest_discover_tests(MetalioHlInitTest)
