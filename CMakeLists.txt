cmake_minimum_required(VERSION 3.25)
project(civ5-port LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(cmake/DecompSources.cmake)
enable_testing()
if(WASI)
  # 1 MB, as the original has; running out of it stops the program.
  add_link_options("-Wl,-z,stack-size=1048576,--stack-first")
endif()

add_library(sqlite STATIC third_party/sqlite/sqlite3.c)
target_include_directories(sqlite SYSTEM PUBLIC third_party/sqlite)
# As in the original's compiler; it decides how reals are read and printed.
target_compile_definitions(sqlite PRIVATE LONGDOUBLE_TYPE=double)
if(WASI)
  target_sources(sqlite PRIVATE platform/web/sqlite_vfs.cpp)
  target_compile_definitions(sqlite PRIVATE
    SQLITE_OS_OTHER=1 SQLITE_THREADSAFE=0 SQLITE_OMIT_LOAD_EXTENSION)
endif()

# zlib 1.2.3, the game's version. Its own code uses K&R functions.
file(GLOB zlib_sources third_party/zlib/*.c)
add_library(zlib STATIC ${zlib_sources})
target_include_directories(zlib SYSTEM PUBLIC third_party/zlib)
target_compile_options(zlib PRIVATE -std=gnu89 -w)

# Lua 5.1.5
file(GLOB lua_sources third_party/lua/*.c)
add_library(lua51 STATIC ${lua_sources})
target_include_directories(lua51 PUBLIC third_party/lua)
if(WASI)
  # Lua raises errors with longjmp, which WASM does through its exception support.
  target_compile_options(lua51 PRIVATE "SHELL:-mllvm -wasm-enable-sjlj")
  target_sources(lua51 PRIVATE platform/web/libc.c)
  target_compile_definitions(lua51 PRIVATE _WASI_EMULATED_PROCESS_CLOCKS)
  target_link_libraries(lua51 PUBLIC setjmp wasi-emulated-process-clocks)
endif()

add_executable(lua_run tests/lua_run.cpp)
target_link_libraries(lua_run PRIVATE lua51)
if(WASI)
  set_target_properties(lua_run PROPERTIES SUFFIX .wasm)
endif()
add_test(NAME lua_run COMMAND lua_run)

# Database: the subset of CvGameDatabase that runs so far.
decomp_sources(db_sources db
  # Connection
  100012e0 10001310 10001390 100013b0 100013d0 10002860 100028a0 100028c0 100028e0 10002900
  10002940 10001190 10003be0 10003c30 100044d0 10004500 10003470 100034e0 10003550 100035f0 100036b0 10003840 100038f0 100039b0 10003a00 10003ad0 10003c80 100044a0 100044b0 100044c0 10005b90 10005c90 10005f10 10005f70 10005fe0 10006070
  # Results
  100066f0 10006700 10006740 100068e0 10006b20 10006770 100067a0 100067d0 10006830 10006930 10006960 10006990 100069b0 100069e0 10006a00 10006a20 10006ac0 10006b00 10006b40 10006b70 10006be0
  10006a40 10006d50 10006ea0 10006f30 10006fe0 100070c0 10007520 10007bd0 10007cd0 10007d30 10007e20 10007e70 10007f30 10007fb0
  10008070 10008210
  # Helpers
  10001b00 10001b20 10002420 10002c20 10002ce0 10071b10
  # BinaryIO
  100062d0 100062e0 100063a0 100063c0
  # ResultsCache
  1000c0e0 1000d3d0 1000db30 1000dcc0 1000dcf0 1000dd30 1000dd80
  # GameInfo in Lua
  1000b300 1000b4c0 1000b570 1000bb10 1000be80 1000bfa0 1000c040
  # XML reader
  10008c60 10009970 100099a0 100099d0 10009a00 1000a750 1000abb0 1000ac80 1000ad60 1000aeb0 1000b080
  # XMLSerializer
  10071580 10071650 10071740 10071ea0 10072240 10072900 100730c0 10073780 100737c0 10073840 10073d10 10074a50
  100758e0 10076120 10076390 100765c0 10076640 10076690
)
# These keep string positions in an unsigned int.
decomp_sources(db_string_positions db 10073d10 10074a50 100758e0)
set_source_files_properties(${db_string_positions} PROPERTIES
  COMPILE_OPTIONS "-include;${PROJECT_SOURCE_DIR}/compat/string_positions.h")
add_library(civ5_db STATIC
  ${db_sources}
  decomp/modules/db/src/database/Results.cpp
  decomp/modules/db/src/database/ResultsCache.cpp
  decomp/modules/db/src/database/XMLSerializer.cpp
  overrides/db/lua_tables.cpp
  overrides/db/other_names.cpp
  overrides/db/sqlite_glue.cpp
  overrides/db/xml_handles.cpp
  overrides/db/xml_serializer.cpp
  overrides/db/xml_tables.cpp
)
target_include_directories(civ5_db PUBLIC
  overrides/include
  compat
  decomp/include
  decomp/modules/db/include
  $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/compat/win32>
)
# Static library: nothing to export. Decomp files that redefine this only cause a warning.
target_compile_definitions(civ5_db PUBLIC CVGAMEDATABASE_API=)
target_compile_options(civ5_db PUBLIC
  "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include \"${PROJECT_SOURCE_DIR}/compat/msvc.h\">")
target_link_libraries(civ5_db PUBLIC sqlite lua51)

foreach(program db_query xml_loader)
  add_executable(${program} tests/${program}.cpp)
  target_link_libraries(${program} PRIVATE civ5_db)
  if(WASI)
    set_target_properties(${program} PROPERTIES SUFFIX .wasm)
  endif()
endforeach()
add_test(NAME db_query COMMAND db_query)

# The expected output is the original DLL's.
add_test(NAME xml_loader COMMAND xml_loader
  "${PROJECT_SOURCE_DIR}/tests/xml_loader.txt" "${PROJECT_SOURCE_DIR}/tests/xml_loader_expected.txt")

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
  10001040 100012c0 100012f0 10001d00 10001fc0 10002060 10002180 100021b0 100021d0 100021f0 10002250
  100025c0 100054b0 10005600 10006290 10006340 100063c0 10006410 10006a30 10007000 10007020
  100070f0 10007130 10007140 10007160 10007500 10008790 10008a60 10008ae0 10008da0 10008db0
  10008ed0 10008ef0 10008f00 10008f60 10008f80 10008ff0 10009120 10009380 100095b0 100095e0
  10009630 100099a0 10009a30 10009d40 10009dc0 10009e40 10009ec0 10009f40 1000ac20 1000adb0
  1000add0 1000b040 1000b060 1000b110 1000b240 1000b260 1000b290 1000b2c0 1000b790 1000b7a0
  1000b7b0 1000cb60 1000e840 1000ead0 1000ecb0
)
list(APPEND loc_sources decomp/modules/loc/src/localization/SharedString.cpp
  overrides/loc/globals.cpp overrides/loc/language.cpp overrides/loc/set_plurality.cpp)
# Characters index a table there; negative ones would read in front of it.
set_source_files_properties("${PROJECT_SOURCE_DIR}/decomp/modules/loc/src/auto/f_1000cb60.cpp" PROPERTIES COMPILE_OPTIONS -funsigned-char)
add_library(civ5_loc STATIC ${loc_sources})
target_include_directories(civ5_loc PUBLIC
  overrides/include decomp/modules/loc/include
  $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/compat/win32>)
target_compile_definitions(civ5_loc PUBLIC CVLOCALIZATION_API= PRIVATE NOMINMAX _LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR)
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

# The engine's list of files and its archives
add_library(civ5_files STATIC overrides/gamecore/engine_catalog.cpp)
target_include_directories(civ5_files PUBLIC overrides/gamecore PRIVATE $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/compat/win32>)

# The installed game
if(NOT CIV5_GAME_DIR)
  foreach(steam "C:/Program Files (x86)/Steam" "C:/Steam" "D:/Steam" "D:/SteamLibrary" "E:/SteamLibrary")
    if(EXISTS "${steam}/steamapps/common/Sid Meier's Civilization V/CivilizationV_DX11.exe")
      set(game_dir "${steam}/steamapps/common/Sid Meier's Civilization V")
      break()
    endif()
  endforeach()
endif()
set(CIV5_GAME_DIR "${game_dir}" CACHE PATH "Sid Meier's Civilization V folder")

# The engine: its steps to build the databases, and its Lua. It needs 16 bytes from the game to check packages.
if(EXISTS "${CIV5_GAME_DIR}/CivilizationV_DX11.exe")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(package_key "${PROJECT_BINARY_DIR}/package_key.cpp")
add_custom_command(OUTPUT "${package_key}"
  COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/read_package_key.py"
    "${CIV5_GAME_DIR}/CivilizationV_DX11.exe" "${package_key}"
  DEPENDS tools/read_package_key.py VERBATIM)
decomp_sources(engine_sources exe
  # MD5
  00485820 00485850 004858f0 004859c0 00486060
  004a6bf0 004b1c30
  # Landmarks and the strategic view, and whether a saved database is up to date
  004a4ff0 004a5100 004a5200 004a5410 0047b0c0 0047b130 0047b1a0 0047b210 0047b280 004a4e30 004a5850
  # Lua: errors, helpers and the main state
  0086a2a0 0086a620 0077c860 0077c8a0 0077c910 0077c9d0 0077ca60 0077cae0
  00776740 00776850 00776890 007768f0 00776a30 007762d0 007769c0 00777a70 00777f70
  # LuaEvents, GameEvents and GameCore
  00758840 006e7300 006ec0e0 007589e0 00758fb0 00759010 00759730 007598b0 00759990
  0076e070 0076e100 0076e260 0076e330 0076e3b0 0077c960 007587a0
  # GameInfo, GameDefines and DB
  006e3b80 006e3e40 006e3f70 006e40e0 006e41d0
  # The name of a map script
  004d66f0 004d67a0
  # Path
  004d68b0 007713a0 007713f0 00771440 00771490 00771660
  # Drawing
  0082ee30
  # The interface's enums
  00779f50
  # Locale
  00762500 00762770 00762810 00762890 00762930 00762d30 00762dc0 00762ed0 00762fe0 00763180 00763260 00763780
)
# The texts of the enums: their names in that file have them.
file(STRINGS decomp/modules/exe/src/auto/f_00779f50.cpp enum_texts REGEX "^extern const char g_str_")
list(TRANSFORM enum_texts REPLACE "^(extern const char g_str_(.+)_[0-9a-f]+\\[\\]).*$" "\\1 = \"\\2\"|")
string(REPLACE ";" "" enum_texts "${enum_texts}")
string(REPLACE "|" ";\n" enum_texts "${enum_texts}")
file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/interface_enum_texts.cpp" CONTENT "${enum_texts}" @ONLY)
file(GLOB engine_port CONFIGURE_DEPENDS overrides/exe/*.cpp)
add_library(civ5_engine STATIC ${engine_sources} ${engine_port} "${package_key}"
  "${PROJECT_BINARY_DIR}/interface_enum_texts.cpp")
target_link_libraries(civ5_engine PUBLIC civ5_loc civ5_files)
if(NOT WASI)
  target_link_libraries(civ5_engine PUBLIC shlwapi)
endif()
# The gameplay DLL has its own of these.
target_compile_definitions(civ5_engine PRIVATE FLua=EngineFLua FCriticalSection=EngineCriticalSection)
add_executable(build_databases tools/build_databases.cpp)
target_link_libraries(build_databases PRIVATE civ5_engine)
add_executable(lua_host tests/lua_host.cpp)
target_link_libraries(lua_host PRIVATE civ5_engine)
add_executable(rules_database tests/rules_database.cpp)
target_link_libraries(rules_database PRIVATE civ5_engine)
add_executable(packages tests/packages.cpp)
target_link_libraries(packages PRIVATE civ5_engine)
add_executable(mods tests/mods.cpp)
target_link_libraries(mods PRIVATE civ5_engine)
add_executable(mod_switching tests/mod_switching.cpp)
target_link_libraries(mod_switching PRIVATE civ5_engine)
add_executable(menu_layout tests/menu_layout.cpp)
target_link_libraries(menu_layout PRIVATE civ5_engine)
add_executable(fonts tests/fonts.cpp)
target_link_libraries(fonts PRIVATE civ5_engine)
add_executable(picture_drawing tests/picture_drawing.cpp)
target_link_libraries(picture_drawing PRIVATE civ5_engine)
add_executable(control_drawing tests/control_drawing.cpp)
target_link_libraries(control_drawing PRIVATE civ5_engine)
if(WASI)
  set_target_properties(build_databases rules_database lua_host packages mods mod_switching menu_layout fonts picture_drawing control_drawing PROPERTIES SUFFIX .wasm)
endif()
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/packages_test")
add_test(NAME packages COMMAND packages "${CIV5_GAME_DIR}" "${PROJECT_BINARY_DIR}/packages_test")
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/mods_test")
add_test(NAME mods COMMAND mods test "${PROJECT_SOURCE_DIR}/tests/mods" "${PROJECT_BINARY_DIR}/mods_test/Civ5ModsDatabase.db"
  "${PROJECT_SOURCE_DIR}/tests/mods_expected.txt" "${CIV5_GAME_DIR}")
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/mod_actions_test")
add_test(NAME mod_actions COMMAND mods actions "${PROJECT_SOURCE_DIR}/tests/mod_actions" "${PROJECT_BINARY_DIR}/mod_actions_test"
  "${PROJECT_SOURCE_DIR}/tests/mod_actions_expected.txt")
# One of the scenarios: each takes some ten seconds.
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/mod_switching_test")
add_test(NAME mod_switching COMMAND mod_switching "${CIV5_GAME_DIR}" "${PROJECT_BINARY_DIR}/mod_switching_test" 1 1)
# The expected output is the original's.
add_test(NAME picture_drawing COMMAND picture_drawing
  "${PROJECT_SOURCE_DIR}/tests/picture_drawing.txt" "${PROJECT_SOURCE_DIR}/tests/picture_drawing_expected.txt")
add_test(NAME control_drawing COMMAND control_drawing
  "${PROJECT_SOURCE_DIR}/tests/control_drawing.txt" "${PROJECT_SOURCE_DIR}/tests/control_drawing_expected.txt")
add_test(NAME control_input COMMAND control_drawing
  "${PROJECT_SOURCE_DIR}/tests/control_input.txt" "${PROJECT_SOURCE_DIR}/tests/control_input_expected.txt")
add_test(NAME window_messages COMMAND control_drawing
  "${PROJECT_SOURCE_DIR}/tests/window_messages.txt" "${PROJECT_SOURCE_DIR}/tests/window_messages_expected.txt")
add_test(NAME interface_frame COMMAND control_drawing
  "${PROJECT_SOURCE_DIR}/tests/interface_frame.txt" "${PROJECT_SOURCE_DIR}/tests/interface_frame_expected.txt")
add_test(NAME control_bounds COMMAND control_drawing
  "${PROJECT_SOURCE_DIR}/tests/control_bounds.txt" "${PROJECT_SOURCE_DIR}/tests/control_bounds_expected.txt")
foreach(part controls screens tips events)
  add_test(NAME script_${part} COMMAND control_drawing
    "${PROJECT_SOURCE_DIR}/tests/script_${part}.txt" "${PROJECT_SOURCE_DIR}/tests/script_${part}_expected.txt")
endforeach()
else()
  message(STATUS "Civ V not found: skipping the engine and the tests that need the game. Set CIV5_GAME_DIR to build them.")
endif()

include(cmake/GameCore.cmake)
