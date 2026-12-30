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

include(cmake/GameCore.cmake)
