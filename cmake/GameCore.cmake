# The gameplay DLL (Brave New World), built from the player's own Civ V SDK install.
set(CIV5_SDK_DIR "" CACHE PATH "Sid Meier's Civilization V SDK folder")
if(NOT CIV5_SDK_DIR)
  foreach(steam "C:/Program Files (x86)/Steam" "C:/Steam" "D:/Steam" "D:/SteamLibrary" "E:/SteamLibrary")
    if(EXISTS "${steam}/steamapps/common/Sid Meier's Civilization V SDK/CvGameCoreSource")
      set(CIV5_SDK_DIR "${steam}/steamapps/common/Sid Meier's Civilization V SDK")
      break()
    endif()
  endforeach()
endif()
if(NOT EXISTS "${CIV5_SDK_DIR}/CvGameCoreSource")
  message(STATUS "Civ V SDK not found: skipping the gameplay DLL. Set CIV5_SDK_DIR to build it.")
  return()
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(core "${PROJECT_BINARY_DIR}/gamecore-src")
set(prepare "${PROJECT_SOURCE_DIR}/tools/prepare_gamecore.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${prepare}" "${PROJECT_SOURCE_DIR}/compat/gamecore/replace/FDebugHelper.h")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${prepare}" "${CIV5_SDK_DIR}/CvGameCoreSource" "${core}"
  COMMAND_ERROR_IS_FATAL ANY)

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

file(GLOB_RECURSE core_sources "${core}/CvGameCoreDLL_Expansion2/*.cpp")
add_library(civ5_gamecore STATIC ${core_sources}
  standins/enums.cpp standins/fireworks.cpp standins/flua.cpp standins/headless_engine.cpp standins/headless_game.cpp
  standins/script_system.cpp standins/worldbuilder.cpp)
target_include_directories(civ5_gamecore PUBLIC
  compat/gamecore
  $<$<BOOL:${WASI}>:${PROJECT_SOURCE_DIR}/compat/win32>
  compat
  "${core}/CvGameCoreDLLUtil/include"
  "${core}/CvWorldBuilderMap/include"
  "${core}/CvLocalization/include"
  "${core}/CvGameDatabase/include"
  "${core}/FirePlace/include"
  "${core}/FirePlace/include/FireWorks"
  "${core}/CvGameCoreDLL_Expansion2"
  "${core}"
  standins
)
target_compile_definitions(civ5_gamecore PUBLIC
  FXS_IS_DLL WIN32 _WINDOWS _USRDLL CVGAMECOREDLL_EXPORTS CvGameDatabaseAPI= CvLocalizationAPI= FINAL_RELEASE _CRT_SECURE_NO_WARNINGS)
target_compile_features(civ5_gamecore PUBLIC cxx_std_14)
set_target_properties(civ5_gamecore PROPERTIES CXX_STANDARD 14)
target_compile_options(civ5_gamecore PUBLIC
  # Old Visual C++ code, but with MinGW's and WASI's own headers.
  -fms-extensions -fms-compatibility -fms-compatibility-version=19.00 -fgnuc-version=12.2.0
  -U_MSC_VER -U_MSC_FULL_VER -U_MSC_BUILD
  -fdelayed-template-parsing
  -fno-strict-aliasing
  # The original reads unset local variables; without this, the same seed plays differently each run.
  -ftrivial-auto-var-init=zero
  -Wno-everything
  "SHELL:-include \"${PROJECT_SOURCE_DIR}/compat/gamecore/prefix.h\"")
target_precompile_headers(civ5_gamecore PRIVATE "${core}/CvGameCoreDLL_Expansion2/CvGameCoreDLLPCH.h")
target_link_libraries(civ5_gamecore PUBLIC lua51 INTERFACE $<LINK_ONLY:civ5_loc>)

add_library(db_layout OBJECT tests/db_layout.cpp)
target_link_libraries(db_layout PRIVATE civ5_db)
add_library(loc_layout OBJECT tests/loc_layout.cpp)
target_link_libraries(loc_layout PRIVATE civ5_loc)
add_executable(gamecore_load tests/gamecore_load.cpp $<TARGET_OBJECTS:db_layout> $<TARGET_OBJECTS:loc_layout>)
add_executable(headless_game tests/headless_game.cpp)
foreach(program gamecore_load headless_game)
  set_target_properties(${program} PROPERTIES CXX_STANDARD 14)
  target_link_libraries(${program} PRIVATE civ5_gamecore)
  if(WIN32)
    target_link_libraries(${program} PRIVATE winmm)
  endif()
  if(WASI)
    set_target_properties(${program} PROPERTIES SUFFIX .wasm)
    # The default stack is 64 KB, too small for the AI.
    target_link_options(${program} PRIVATE -Wl,-z,stack-size=8388608)
  endif()
endforeach()
add_test(NAME gamecore_load COMMAND gamecore_load)

# A short game with the real rules, when the game is installed.
get_filename_component(game_dir "${CIV5_SDK_DIR}/../Sid Meier's Civilization V" ABSOLUTE)
set(CIV5_GAME_DIR "${game_dir}" CACHE PATH "Sid Meier's Civilization V folder")
if(EXISTS "${CIV5_GAME_DIR}/Assets/Maps")
  add_test(NAME rules_database COMMAND "${Python3_EXECUTABLE}"
    "${PROJECT_SOURCE_DIR}/tools/build_database.py" "${CIV5_GAME_DIR}" "${PROJECT_BINARY_DIR}/rules.db")
  add_test(NAME text_database COMMAND "${Python3_EXECUTABLE}"
    "${PROJECT_SOURCE_DIR}/tools/build_text_database.py" "${CIV5_GAME_DIR}" "${PROJECT_BINARY_DIR}/text")
  add_test(NAME headless_game COMMAND headless_game "${PROJECT_BINARY_DIR}/rules.db"
    "${PROJECT_BINARY_DIR}/text/Localization-Merged.db" "${CIV5_GAME_DIR}" 50)
  set_tests_properties(rules_database text_database PROPERTIES FIXTURES_SETUP rules)
  set_tests_properties(headless_game PROPERTIES FIXTURES_REQUIRED rules TIMEOUT 300)
  # The expected output is the original DLL's.
  add_test(NAME localization COMMAND localization "${CIV5_GAME_DIR}/Locale/icudt44l.dat"
    "${PROJECT_SOURCE_DIR}/tests/localization.txt" "${PROJECT_SOURCE_DIR}/tests/localization_expected.txt")
else()
  message(STATUS "Civ V not found: skipping the localization and headless game tests. Set CIV5_GAME_DIR to run it.")
endif()
