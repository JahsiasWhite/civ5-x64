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
add_library(civ5_gamecore STATIC ${core_sources})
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
)
target_compile_definitions(civ5_gamecore PUBLIC
  FXS_IS_DLL WIN32 _WINDOWS _USRDLL CVGAMECOREDLL_EXPORTS FINAL_RELEASE _CRT_SECURE_NO_WARNINGS)
target_compile_features(civ5_gamecore PUBLIC cxx_std_14)
set_target_properties(civ5_gamecore PROPERTIES CXX_STANDARD 14)
target_compile_options(civ5_gamecore PUBLIC
  # Old Visual C++ code, but with MinGW's and WASI's own headers.
  -fms-extensions -fms-compatibility -fms-compatibility-version=19.00 -fgnuc-version=12.2.0
  -U_MSC_VER -U_MSC_FULL_VER -U_MSC_BUILD
  -fdelayed-template-parsing
  -fno-strict-aliasing
  -Wno-everything
  "SHELL:-include \"${PROJECT_SOURCE_DIR}/compat/gamecore/prefix.h\"")
target_precompile_headers(civ5_gamecore PRIVATE "${core}/CvGameCoreDLL_Expansion2/CvGameCoreDLLPCH.h")
target_link_libraries(civ5_gamecore PUBLIC lua51)
