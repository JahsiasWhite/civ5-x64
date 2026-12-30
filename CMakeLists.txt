cmake_minimum_required(VERSION 3.25)
project(civ5-port LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(cmake/DecompSources.cmake)
enable_testing()

add_library(sqlite STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite SYSTEM PUBLIC third_party/sqlite)
if(WASI)
  target_sources(sqlite PRIVATE platform/web/sqlite_vfs.cpp)
  target_compile_definitions(sqlite PRIVATE
    SQLITE_OS_OTHER=1 SQLITE_THREADSAFE=0 SQLITE_OMIT_LOAD_EXTENSION)
endif()

# Database: the subset of CvGameDatabase that runs so far.
decomp_sources(db_sources db
  # Connection
  10001390 100013b0 100013d0 10002860 100028a0 100028c0 100028e0 10002900
  10002940 10003470 100034e0 10003550 100035f0 100036b0 10003840 100038f0 100039b0 10003a00 10003ad0 10003c80 100044a0 100044b0 10005b90 10005c90 10005f10 10005f70 10005fe0 10006070
  # Results
  100066f0 10006700 10006740 100067a0 100067d0 10006830 10006990 100069e0 10006a00 10006a20 10006ac0 10006b00 10006b40 10006be0
  10006a40 10006d50 10006ea0 10006fe0 100070c0 10007520 10007bd0 10007cd0 10007d30 10007e20 10007e70 10007f30 10007fb0
  10008070 10008210
  # Helpers
  10001b20 10002420 10002c20 10002ce0
)
add_library(civ5_db STATIC
  ${db_sources}
  decomp/modules/db/src/database/Results.cpp
  overrides/db/sqlite_glue.cpp
  overrides/db/other_names.cpp
)
target_include_directories(civ5_db PUBLIC
  overrides/include
  compat
  decomp/include
  decomp/modules/db/include
)
# Static library: nothing to export. Decomp files that redefine this only cause a warning.
target_compile_definitions(civ5_db PUBLIC CVGAMEDATABASE_API=)
target_compile_options(civ5_db PUBLIC
  "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include \"${PROJECT_SOURCE_DIR}/compat/msvc.h\">")
target_link_libraries(civ5_db PUBLIC sqlite)

add_executable(db_query tests/db_query.cpp)
target_link_libraries(db_query PRIVATE civ5_db)
if(WASI)
  set_target_properties(db_query PROPERTIES SUFFIX .wasm)
endif()
add_test(NAME db_query COMMAND db_query)

# ICU 4.4, as the game's localization DLL uses it: the files that library needs, and its settings.
file(GLOB icu_common CONFIGURE_DEPENDS third_party/icu/common/*.c third_party/icu/common/*.cpp)
file(GLOB icu_i18n CONFIGURE_DEPENDS third_party/icu/i18n/*.c third_party/icu/i18n/*.cpp)
# These are included by other files.
list(FILTER icu_common EXCLUDE REGEX "_data\\.c$")
add_library(icu_common OBJECT ${icu_common} third_party/icu/stubdata/stubdata.c)
add_library(icu_i18n OBJECT ${icu_i18n})
target_compile_definitions(icu_common PRIVATE U_COMMON_IMPLEMENTATION)
target_compile_definitions(icu_i18n PRIVATE U_I18N_IMPLEMENTATION)
add_library(icu STATIC $<TARGET_OBJECTS:icu_common> $<TARGET_OBJECTS:icu_i18n>)
foreach(library icu_common icu_i18n icu)
  target_include_directories(${library} SYSTEM PUBLIC
    $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/platform/web/icu>
    third_party/icu/common third_party/icu/i18n)
  target_compile_definitions(${library}
    PUBLIC U_STATIC_IMPLEMENTATION UCONFIG_NO_SERVICE=1 UCONFIG_NO_LEGACY_CONVERSION=1
    PRIVATE $<$<BOOL:${WASI}>:_WASI_EMULATED_SIGNAL>)
  set_target_properties(${library} PROPERTIES CXX_STANDARD 14)
  target_compile_options(${library} PRIVATE -O2 -w -fno-strict-aliasing)
endforeach()

# Localization
decomp_sources(loc_sources loc
  10001000 10002180 100021b0 100021d0 100021f0 10006340 10007000
  10008da0 10008ef0 10008f00 10009d40 10009dc0 10009e40 10009ec0
  1000adb0 1000add0 1000b040 1000b110 1000b260 1000b290 1000b2c0 1000b790 1000b7a0 1000ecb0
)
file(GLOB loc_port CONFIGURE_DEPENDS overrides/loc/*.cpp)
add_library(civ5_loc STATIC ${loc_sources} ${loc_port})
target_include_directories(civ5_loc PUBLIC
  decomp/modules/loc/include
  $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/compat/win32>)
target_compile_definitions(civ5_loc PUBLIC CVLOCALIZATION_API= PRIVATE NOMINMAX)
target_compile_options(civ5_loc PUBLIC
  "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include \"${PROJECT_SOURCE_DIR}/compat/tr1.h\">")
target_link_libraries(civ5_loc PUBLIC civ5_db icu)
if(WASI)
  target_link_libraries(civ5_loc PUBLIC wasi-emulated-signal)
endif()

add_executable(localization tests/localization.cpp)
target_link_libraries(localization PRIVATE civ5_loc)
if(WASI)
  set_target_properties(localization PROPERTIES SUFFIX .wasm)
endif()

include(cmake/GameCore.cmake)
