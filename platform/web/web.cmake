# What the browser build adds to the targets
set(CMAKE_EXECUTABLE_SUFFIX .wasm)
set(web "${PROJECT_SOURCE_DIR}/platform/web")

target_sources(sqlite PRIVATE "${web}/sqlite_vfs.cpp")
target_compile_definitions(sqlite PRIVATE
  SQLITE_OS_OTHER=1 SQLITE_THREADSAFE=0 SQLITE_OMIT_LOAD_EXTENSION)

# Lua raises errors with longjmp, which WASM does through its exception support.
target_compile_options(lua51 PRIVATE "SHELL:-mllvm -wasm-enable-sjlj")
target_sources(lua51 PRIVATE "${web}/libc.c")
target_compile_definitions(lua51 PRIVATE _WASI_EMULATED_PROCESS_CLOCKS)
target_link_libraries(lua51 PUBLIC setjmp wasi-emulated-process-clocks)

foreach(library icu_common icu_i18n icu)
  target_include_directories(${library} SYSTEM BEFORE PUBLIC "${web}/icu")
  target_compile_definitions(${library} PRIVATE _WASI_EMULATED_SIGNAL)
endforeach()

target_include_directories(civ5_db PUBLIC "${web}/win32")
target_include_directories(civ5_loc PUBLIC "${web}/win32")
target_link_libraries(civ5_loc PUBLIC wasi-emulated-signal)
target_include_directories(civ5_files PRIVATE "${web}/win32")
if(TARGET civ5_gamecore)
  target_include_directories(civ5_gamecore BEFORE PUBLIC "${web}/win32")
endif()

# What game.html runs
if(TARGET civ5)
  target_sources(civ5 PRIVATE "${web}/main.cpp" "${web}/renderer.cpp")
  target_link_options(civ5 PRIVATE -mexec-model=reactor)
endif()

if(EXISTS "${CIV5_GAME_DIR}/CivilizationV_DX11.exe")
  add_test(NAME shaders COMMAND node "${web}/shaders_test.mjs" "${CIV5_GAME_DIR}/CivilizationV_DX11.exe"
    "${PROJECT_SOURCE_DIR}/overrides/exe/interface_shaders.cpp")
endif()
