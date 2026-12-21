# The "Continue the series" label of an open series (Library). The I18n keys are generated
# (not in git): build this test's own copy, as settings_persistence does.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SERIES_LABEL_I18N ${CMAKE_CURRENT_BINARY_DIR}/i18n)
file(MAKE_DIRECTORY ${SERIES_LABEL_I18N})
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/gen_i18n.py ${REPO_ROOT}/lib/I18n/translations ${SERIES_LABEL_I18N}
  WORKING_DIRECTORY ${REPO_ROOT}
  RESULT_VARIABLE SERIES_LABEL_I18N_RESULT
  OUTPUT_QUIET)
if(NOT SERIES_LABEL_I18N_RESULT EQUAL 0)
  message(FATAL_ERROR "Failed to generate the I18n tables for SeriesContinueLabelTest")
endif()

add_executable(SeriesContinueLabelTest SeriesContinueLabelTest.cpp)
target_include_directories(SeriesContinueLabelTest BEFORE PRIVATE ${SERIES_LABEL_I18N} ${REPO_ROOT}/src)
target_link_libraries(SeriesContinueLabelTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SeriesContinueLabelTest)
