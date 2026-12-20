# CrossPointSettings load and binary migrations on the fault-injecting card
# (test/support/fault_storage). The source is copied next to the build so that its
# quoted includes (SettingsList.h, QuickActions.h) resolve to this test's stubs.
set(SETTINGS_SRC ${CMAKE_CURRENT_BINARY_DIR}/CrossPointSettings.cpp)
configure_file(${REPO_ROOT}/src/CrossPointSettings.cpp ${SETTINGS_SRC} COPYONLY)

# The I18n tables are generated (not in git): build this test's own copy, as date_formatting does.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(SETTINGS_I18N ${CMAKE_CURRENT_BINARY_DIR}/i18n)
file(MAKE_DIRECTORY ${SETTINGS_I18N})
execute_process(
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/gen_i18n.py ${REPO_ROOT}/lib/I18n/translations ${SETTINGS_I18N}
  WORKING_DIRECTORY ${REPO_ROOT}
  RESULT_VARIABLE SETTINGS_I18N_RESULT
  OUTPUT_QUIET)
if(NOT SETTINGS_I18N_RESULT EQUAL 0)
  message(FATAL_ERROR "Failed to generate the I18n tables for SettingsPersistenceTest")
endif()

add_executable(SettingsPersistenceTest
  SettingsPersistenceTest.cpp
  ${SETTINGS_SRC}
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp
  ${REPO_ROOT}/lib/ClockZone/ClockZone.cpp
  ${SETTINGS_I18N}/I18nStrings.cpp
  ${REPO_ROOT}/src/network/FirmwareVersion.cpp
)
target_compile_definitions(SettingsPersistenceTest PRIVATE
  SIMULATOR SIMULATOR_DEVICE_EEGO_A4 ORBITINK_APP_CAP_USB_DRIVE=1)
target_include_directories(SettingsPersistenceTest BEFORE PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${SETTINGS_I18N}
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/src
  ${REPO_ROOT}/include
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/I18n
  ${REPO_ROOT}/lib/AppVersion
  ${REPO_ROOT}/lib/ClockZone
  ${REPO_ROOT}/lib/ScalableFont
)
target_link_libraries(SettingsPersistenceTest PRIVATE crosspoint_test_common GTest::gtest_main ArduinoJson)
gtest_discover_tests(SettingsPersistenceTest)
