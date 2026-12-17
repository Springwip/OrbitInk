FetchContent_GetProperties(arduinojson)
add_test(NAME SettingsThemeMigrationRegression
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_theme_migration.py
    --cxx ${CMAKE_CXX_COMPILER} --arduinojson ${arduinojson_SOURCE_DIR}/src)
