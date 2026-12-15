add_executable(ClockZoneTest
  ClockZoneTest.cpp
  ${REPO_ROOT}/lib/ClockZone/ClockZone.cpp
)
target_include_directories(ClockZoneTest PRIVATE ${REPO_ROOT}/lib/ClockZone)
target_link_libraries(ClockZoneTest PRIVATE GTest::gtest_main)
gtest_discover_tests(ClockZoneTest)
