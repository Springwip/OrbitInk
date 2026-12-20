# BookOrbitDeviceScan against the shared fault-injecting card (test/support/fault_storage)
# and stubs for the Library index, the match check and the download index. The source is
# copied next to the stubs so its quoted includes ("CrossPointSettings.h" ...) find them.
set(DEVICE_SCAN_SRC ${CMAKE_CURRENT_BINARY_DIR}/BookOrbitDeviceScan.cpp)
configure_file(${REPO_ROOT}/src/BookOrbitDeviceScan.cpp ${DEVICE_SCAN_SRC} COPYONLY)
configure_file(${REPO_ROOT}/src/BookOrbitDeviceScan.h ${CMAKE_CURRENT_BINARY_DIR}/BookOrbitDeviceScan.h COPYONLY)

add_executable(BookOrbitDeviceScanTest BookOrbitDeviceScanTest.cpp ${DEVICE_SCAN_SRC}
  ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp)
target_include_directories(BookOrbitDeviceScanTest BEFORE PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/support/fault_storage
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/Serialization
)
target_link_libraries(BookOrbitDeviceScanTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(BookOrbitDeviceScanTest)
