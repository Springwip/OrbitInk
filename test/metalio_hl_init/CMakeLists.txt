# The SDK's EPDiy sources (nested submodule) copied to the build tree, with the part of SDK
# patch 0011 that changes them: the checkout's own SDK tree is never touched.
set(EPDIY_COPY ${CMAKE_CURRENT_BINARY_DIR}/sdk)
set(EPDIY_PATCH ${REPO_ROOT}/patches/freeink-sdk/0011-epdiy-refused-framebuffers.patch)
if(NOT EXISTS ${REPO_ROOT}/freeink-sdk/libs/display/epdiy/src/highlevel.c)
  message(FATAL_ERROR "EPDiy is missing: git submodule update --init --recursive")
endif()
execute_process(COMMAND git -C ${REPO_ROOT}/freeink-sdk/libs/display/epdiy rev-parse HEAD
  OUTPUT_VARIABLE EPDIY_PIN OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
file(REMOVE_RECURSE ${EPDIY_COPY})
file(MAKE_DIRECTORY ${EPDIY_COPY}/libs/display/epdiy)
execute_process(
  COMMAND git -C ${REPO_ROOT}/freeink-sdk/libs/display/epdiy archive ${EPDIY_PIN} src
  COMMAND ${CMAKE_COMMAND} -E chdir ${EPDIY_COPY}/libs/display/epdiy tar x
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND ${CMAKE_COMMAND} -E env GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}
          git apply --include=libs/display/epdiy/* ${EPDIY_PATCH}
  WORKING_DIRECTORY ${EPDIY_COPY}
  COMMAND_ERROR_IS_FATAL ANY)

# highlevel.c is C, built with assertions compiled out (NDEBUG) as a release build is, and its
# malloc/free routed to the counting allocator of EpdStubs.c.
add_library(MetalioEpdStubs STATIC EpdStubs.c)
target_include_directories(MetalioEpdStubs PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${EPDIY_COPY}/libs/display/epdiy/src
)

add_library(MetalioHighlevel STATIC ${EPDIY_COPY}/libs/display/epdiy/src/highlevel.c)
target_link_libraries(MetalioHighlevel PUBLIC MetalioEpdStubs)
target_compile_definitions(MetalioHighlevel PRIVATE NDEBUG malloc=hl_malloc free=hl_free)

add_executable(MetalioHlInitTest MetalioHlInitTest.cpp)
target_link_libraries(MetalioHlInitTest PRIVATE MetalioHighlevel MetalioEpdStubs GTest::gtest_main)
gtest_discover_tests(MetalioHlInitTest)
