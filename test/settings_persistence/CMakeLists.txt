# CrossPointSettings load and binary migrations on the fault-injecting card
# (test/support/fault_storage). The source is copied next to the build so that its
# quoted includes (SettingsList.h, QuickActions.h) resolve to this test's stubs.
set(SETTINGS_SRC ${CMAKE_CURRENT_BINARY_DIR}/CrossPointSettings.cpp)
configure_file(${REPO_ROOT}/src/CrossPointSettings.cpp ${SETTINGS_SRC} COPYONLY)

add_executable(SettingsPersistenceTest
  SettingsPersistenceTest.cpp
  ${SETTINGS_SRC}
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp
  ${REPO_ROOT}/lib/ClockZone/ClockZone.cpp
  ${REPO_ROOT}/lib/I18n/I18nStrings.cpp
  ${REPO_ROOT}/src/network/FirmwareVersion.cpp
)
target_compile_definitions(SettingsPersistenceTest PRIVATE
  SIMULATOR SIMULATOR_DEVICE_EEGO_A4 ORBITINK_APP_CAP_USB_DRIVE=1)
target_include_directories(SettingsPersistenceTest BEFORE PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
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
