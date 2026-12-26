cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(language_cache_tests LANGUAGES CXX)
  set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
  enable_testing()
endif()
add_executable(FlashReadOnlyTest FlashReadOnlyTest.cpp
  ${REPO_ROOT}/lib/HalFlashPartition/HalFlashPartition.cpp)
target_include_directories(FlashReadOnlyTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/HalFlashPartition)
target_compile_definitions(FlashReadOnlyTest PRIVATE SIMULATOR)
target_compile_features(FlashReadOnlyTest PRIVATE cxx_std_20)
target_compile_options(FlashReadOnlyTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME FlashReadOnlyTest COMMAND FlashReadOnlyTest)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(LANGUAGE_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${LANGUAGE_GENERATED}")
file(GLOB_RECURSE LANGUAGE_USAGE CONFIGURE_DEPENDS ${REPO_ROOT}/src/*.cpp ${REPO_ROOT}/src/*.h
  ${REPO_ROOT}/lib/*.cpp ${REPO_ROOT}/lib/*.h)
list(FILTER LANGUAGE_USAGE EXCLUDE REGEX "I18n(Keys|Strings)\\.(cpp|h)$")
add_custom_command(OUTPUT ${LANGUAGE_GENERATED}/I18nKeys.h ${LANGUAGE_GENERATED}/I18nStrings.h
  ${LANGUAGE_GENERATED}/I18nStrings.cpp
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/gen_i18n.py
  ${REPO_ROOT}/lib/I18n/translations ${LANGUAGE_GENERATED} --strip-unused
  --src-dirs ${REPO_ROOT}/src ${REPO_ROOT}/lib
  DEPENDS ${REPO_ROOT}/scripts/gen_i18n.py ${REPO_ROOT}/lib/I18n/translations/english.yaml
    ${REPO_ROOT}/lib/I18n/languages.json ${LANGUAGE_USAGE}
  WORKING_DIRECTORY ${REPO_ROOT} VERBATIM)
add_custom_target(LanguageTestSchema DEPENDS ${LANGUAGE_GENERATED}/I18nKeys.h
  ${LANGUAGE_GENERATED}/I18nStrings.h ${LANGUAGE_GENERATED}/I18nStrings.cpp)
add_executable(LanguageSettingsAtomicTest AtomicFileTest.cpp ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp)
target_include_directories(LanguageSettingsAtomicTest PRIVATE ${REPO_ROOT}/lib/Serialization)
target_compile_features(LanguageSettingsAtomicTest PRIVATE cxx_std_20)
target_compile_options(LanguageSettingsAtomicTest PRIVATE -Wall -Wextra -Werror)
add_test(NAME LanguageSettingsAtomicTest COMMAND LanguageSettingsAtomicTest)
add_test(NAME LanguageGeneratorTest COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/generator_test.py ${REPO_ROOT})
add_test(NAME LanguageBuiltinTest COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/builtin_test.py ${REPO_ROOT})
add_test(NAME I18nTranslationTest COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/test/scripts/test_i18n.py)


# Per-request portal language: needs French built in, like the device firmware.
set(LANGUAGE_GENERATED_FR "${CMAKE_CURRENT_BINARY_DIR}/generated-fr")
file(MAKE_DIRECTORY "${LANGUAGE_GENERATED_FR}")
add_custom_command(OUTPUT ${LANGUAGE_GENERATED_FR}/I18nKeys.h ${LANGUAGE_GENERATED_FR}/I18nStrings.h
  ${LANGUAGE_GENERATED_FR}/I18nStrings.cpp
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/gen_i18n.py
  ${REPO_ROOT}/lib/I18n/translations ${LANGUAGE_GENERATED_FR} --strip-unused --builtin-langs en,fr
  --src-dirs ${REPO_ROOT}/src ${REPO_ROOT}/lib
  DEPENDS ${REPO_ROOT}/scripts/gen_i18n.py ${REPO_ROOT}/lib/I18n/translations/english.yaml
    ${REPO_ROOT}/lib/I18n/translations/french.yaml ${REPO_ROOT}/lib/I18n/languages.json ${LANGUAGE_USAGE}
  WORKING_DIRECTORY ${REPO_ROOT} VERBATIM)
add_custom_target(LanguageTestSchemaFr DEPENDS ${LANGUAGE_GENERATED_FR}/I18nKeys.h
  ${LANGUAGE_GENERATED_FR}/I18nStrings.h ${LANGUAGE_GENERATED_FR}/I18nStrings.cpp)
find_package(Threads REQUIRED)
add_executable(I18nScopedLanguageTest I18nScopedLanguageTest.cpp
  ${REPO_ROOT}/lib/I18n/I18n.cpp ${LANGUAGE_GENERATED_FR}/I18nStrings.cpp)
add_dependencies(I18nScopedLanguageTest LanguageTestSchemaFr)
target_include_directories(I18nScopedLanguageTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${LANGUAGE_GENERATED_FR} ${REPO_ROOT}/lib/I18n)
target_compile_definitions(I18nScopedLanguageTest PRIVATE SIMULATOR)
target_compile_features(I18nScopedLanguageTest PRIVATE cxx_std_20)
target_compile_options(I18nScopedLanguageTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(I18nScopedLanguageTest PRIVATE Threads::Threads)
add_test(NAME I18nScopedLanguageTest COMMAND I18nScopedLanguageTest)

# Built-in languages only: a code that is not built in (an SD install by an earlier firmware) starts in English.
add_executable(I18nBuiltinOnlyTest I18nBuiltinOnlyTest.cpp
  ${REPO_ROOT}/lib/I18n/I18n.cpp ${LANGUAGE_GENERATED_FR}/I18nStrings.cpp)
add_dependencies(I18nBuiltinOnlyTest LanguageTestSchemaFr)
target_include_directories(I18nBuiltinOnlyTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${LANGUAGE_GENERATED_FR} ${REPO_ROOT}/lib/I18n)
target_compile_definitions(I18nBuiltinOnlyTest PRIVATE SIMULATOR)
target_compile_features(I18nBuiltinOnlyTest PRIVATE cxx_std_20)
target_compile_options(I18nBuiltinOnlyTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME I18nBuiltinOnlyEnglishTest COMMAND I18nBuiltinOnlyTest EN EN)
add_test(NAME I18nBuiltinOnlyFrenchTest COMMAND I18nBuiltinOnlyTest FR FR)
add_test(NAME I18nBuiltinOnlyNotBuiltInTest COMMAND I18nBuiltinOnlyTest DE EN)

# A downloaded language, made by the same script as the ones online.
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/languages/de.lang
  COMMAND ${Python3_EXECUTABLE} ${REPO_ROOT}/scripts/build_languages.py ${CMAKE_CURRENT_BINARY_DIR}/languages
  DEPENDS ${REPO_ROOT}/scripts/build_languages.py ${REPO_ROOT}/scripts/gen_i18n.py
    ${REPO_ROOT}/lib/I18n/translations/english.yaml ${REPO_ROOT}/lib/I18n/downloadable/german.yaml
    ${REPO_ROOT}/lib/I18n/downloadable/translated-from.json
  VERBATIM)
add_custom_target(LanguageTestPacks DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/languages/de.lang)
add_executable(I18nPackTest I18nPackTest.cpp
  ${REPO_ROOT}/lib/I18n/I18n.cpp ${LANGUAGE_GENERATED_FR}/I18nStrings.cpp)
add_dependencies(I18nPackTest LanguageTestSchemaFr LanguageTestPacks)
target_include_directories(I18nPackTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${LANGUAGE_GENERATED_FR} ${REPO_ROOT}/lib/I18n)
target_compile_definitions(I18nPackTest PRIVATE SIMULATOR)
target_compile_features(I18nPackTest PRIVATE cxx_std_20)
target_compile_options(I18nPackTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME I18nPackTest COMMAND I18nPackTest ${CMAKE_CURRENT_BINARY_DIR}/languages/de.lang)
