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

file(GLOB_RECURSE core_sources "${core}/CvGameCoreDLL_Expansion2/*.cpp")
add_library(civ5_gamecore STATIC ${core_sources}
  overrides/gamecore/fireworks.cpp overrides/gamecore/flua.cpp overrides/gamecore/util.cpp
  overrides/gamecore/world_builder_map.cpp overrides/gamecore/engine_heap.cpp overrides/gamecore/engine_files.cpp
  overrides/gamecore/engine_logs.cpp overrides/gamecore/engine_config.cpp overrides/gamecore/engine_settings.cpp)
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
target_link_libraries(civ5_gamecore PUBLIC lua51 civ5_files INTERFACE $<LINK_ONLY:civ5_loc>)

add_library(db_layout OBJECT tests/db_layout.cpp)
target_link_libraries(db_layout PRIVATE civ5_db)
add_library(loc_layout OBJECT tests/loc_layout.cpp)
target_link_libraries(loc_layout PRIVATE civ5_loc)
add_executable(gamecore_load tests/gamecore_load.cpp $<TARGET_OBJECTS:db_layout> $<TARGET_OBJECTS:loc_layout>)
set_target_properties(gamecore_load PROPERTIES CXX_STANDARD 14)
target_link_libraries(gamecore_load PRIVATE civ5_gamecore)
if(WIN32)
  target_link_libraries(gamecore_load PRIVATE winmm)
endif()
if(WASI)
  set_target_properties(gamecore_load PROPERTIES SUFFIX .wasm)
endif()
add_test(NAME gamecore_load COMMAND gamecore_load)

foreach(test map_files engine_files engine_config file_list)
  add_executable(${test} tests/${test}.cpp)
  set_target_properties(${test} PROPERTIES CXX_STANDARD 14)
  target_link_libraries(${test} PRIVATE civ5_gamecore)
  if(WIN32)
    target_link_libraries(${test} PRIVATE winmm)
  endif()
  if(WASI)
    set_target_properties(${test} PROPERTIES SUFFIX .wasm)
  endif()
endforeach()
add_test(NAME engine_files COMMAND engine_files "${PROJECT_BINARY_DIR}/files_test")
add_test(NAME engine_config COMMAND engine_config "${PROJECT_BINARY_DIR}/config_test")

if(EXISTS "${CIV5_GAME_DIR}/Resource/Common")
  set(game_files "${CIV5_GAME_DIR}")
endif()
add_test(NAME file_list COMMAND file_list "${PROJECT_BINARY_DIR}/list_test" ${game_files})

# The DLL together with the engine that starts it
if(TARGET civ5_engine)
  add_library(civ5_game STATIC overrides/gamecore/game_core.cpp overrides/gamecore/engine_utility.cpp
    overrides/gamecore/engine_script_system.cpp
    overrides/gamecore/engine_interface.cpp
    overrides/gamecore/game_starter.cpp overrides/gamecore/game_view.cpp overrides/gamecore/turn_state.cpp
    overrides/gamecore/game_saver.cpp overrides/gamecore/hall_of_fame.cpp overrides/gamecore/save_header.cpp overrides/gamecore/save_stream.cpp
    overrides/gamecore/app_start.cpp overrides/gamecore/lua_options.cpp overrides/gamecore/lua_pregame.cpp overrides/gamecore/lua_ui.cpp
    overrides/gamecore/lua_ui_game.cpp overrides/gamecore/lua_network.cpp)
  set_target_properties(civ5_game PROPERTIES CXX_STANDARD 14)
  target_link_libraries(civ5_game PUBLIC civ5_gamecore zlib INTERFACE $<LINK_ONLY:civ5_engine>)
  foreach(test gamecore_start gamecore_game gamecore_turns gamecore_saves)
    add_executable(${test} tests/${test}.cpp)
    set_target_properties(${test} PROPERTIES CXX_STANDARD 14)
    target_link_libraries(${test} PRIVATE civ5_game)
    if(WIN32)
      target_link_libraries(${test} PRIVATE winmm)
    endif()
    if(WASI)
      set_target_properties(${test} PROPERTIES SUFFIX .wasm)
    endif()
  endforeach()

  # The game's window: a program on x64, and what game.html runs in the browser
  if(WASI)
    add_executable(civ5 platform/web/main.cpp platform/web/renderer.cpp)
    set_target_properties(civ5 PROPERTIES SUFFIX .wasm)
    target_link_options(civ5 PRIVATE -mexec-model=reactor)
  else()
    add_executable(civ5 platform/win64/main.cpp platform/win64/window.cpp platform/win64/renderer.cpp)
    target_link_libraries(civ5 PRIVATE d3d11 dxgi winmm)
    target_compile_definitions(civ5 PRIVATE
      "CIV5_GAME=\"${CIV5_GAME_DIR}\"" "CIV5_DATABASES=\"${PROJECT_BINARY_DIR}/databases\"")
  endif()
  target_link_libraries(civ5 PRIVATE $<LINK_ONLY:civ5_game> civ5_engine)
  add_executable(window tests/window.cpp)
  target_link_libraries(window PRIVATE $<LINK_ONLY:civ5_game> civ5_engine)
  if(WASI)
    set_target_properties(window PROPERTIES SUFFIX .wasm)
  else()
    target_sources(window PRIVATE platform/win64/window.cpp platform/win64/renderer.cpp)
    target_link_libraries(window PRIVATE d3d11 dxgi winmm)
  endif()
endif()

# These need the installed game.
if(EXISTS "${CIV5_GAME_DIR}/Assets/Maps")
  set(databases "${PROJECT_BINARY_DIR}/databases")
  file(MAKE_DIRECTORY "${databases}")
  add_test(NAME build_databases COMMAND build_databases "${CIV5_GAME_DIR}" "${databases}")
  set_tests_properties(build_databases PROPERTIES FIXTURES_SETUP databases)
  foreach(test rules_database lua_host menu_layout gamecore_start gamecore_game gamecore_turns gamecore_saves)
    add_test(NAME ${test} COMMAND ${test} "${CIV5_GAME_DIR}" "${databases}")
    set_tests_properties(${test} PROPERTIES FIXTURES_REQUIRED databases)
  endforeach()
  # The window's program brings the databases up to date, which would disturb the others.
  set(window_databases "${PROJECT_BINARY_DIR}/window_test")
  add_test(NAME window_databases COMMAND ${CMAKE_COMMAND} "-DFROM=${databases}" "-DTO=${window_databases}"
    -P "${PROJECT_SOURCE_DIR}/cmake/CopyDatabases.cmake")
  set_tests_properties(window_databases PROPERTIES FIXTURES_REQUIRED databases FIXTURES_SETUP window_databases)
  add_test(NAME window COMMAND window "${CIV5_GAME_DIR}" "${window_databases}")
  set_tests_properties(window PROPERTIES FIXTURES_REQUIRED window_databases)
  add_test(NAME fonts COMMAND fonts "${CIV5_GAME_DIR}")
  if(WASI)
    add_test(NAME shaders COMMAND node "${PROJECT_SOURCE_DIR}/tests/shaders.mjs" "${CIV5_GAME_DIR}/CivilizationV_DX11.exe"
      "${PROJECT_SOURCE_DIR}/overrides/exe/interface_shaders.cpp")
  endif()
  add_test(NAME map_files COMMAND map_files "${PROJECT_BINARY_DIR}/saved.Civ5Map"
    "${CIV5_GAME_DIR}/Assets" "${CIV5_GAME_DIR}/Tutorials")
  # The expected output is the original DLL's.
  add_test(NAME localization COMMAND localization "${CIV5_GAME_DIR}/Locale/icudt44l.dat"
    "${PROJECT_SOURCE_DIR}/tests/localization.txt" "${PROJECT_SOURCE_DIR}/tests/localization_expected.txt")
endif()
