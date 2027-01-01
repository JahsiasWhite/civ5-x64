# WASM (wasm32-wasip1) with stock clang and the wasi-sdk sysroot and runtime.
set(CMAKE_SYSTEM_NAME WASI)
set(CMAKE_SYSTEM_PROCESSOR wasm32)

if(DEFINED ENV{WASI_DIR})
  file(TO_CMAKE_PATH "$ENV{WASI_DIR}" wasi_dir)
elseif(DEFINED ENV{USERPROFILE})
  file(TO_CMAKE_PATH "$ENV{USERPROFILE}/.wasi-sdk/34" wasi_dir)
else()
  set(wasi_dir "$ENV{HOME}/.wasi-sdk/34")
endif()

find_program(WASI_CLANG clang PATHS "$ENV{ProgramFiles}/LLVM/bin" REQUIRED)
get_filename_component(llvm_bin "${WASI_CLANG}" DIRECTORY)
find_program(WASI_CLANGXX clang++ HINTS "${llvm_bin}" REQUIRED)
find_program(WASI_AR llvm-ar HINTS "${llvm_bin}" REQUIRED)
find_program(WASI_RANLIB llvm-ranlib HINTS "${llvm_bin}" REQUIRED)

set(CMAKE_C_COMPILER "${WASI_CLANG}")
set(CMAKE_CXX_COMPILER "${WASI_CLANGXX}")
set(CMAKE_AR "${WASI_AR}")
set(CMAKE_RANLIB "${WASI_RANLIB}")
set(CMAKE_C_COMPILER_TARGET wasm32-wasip1)
set(CMAKE_CXX_COMPILER_TARGET wasm32-wasip1)
set(CMAKE_SYSROOT "${wasi_dir}/wasi-sysroot-34.0")
set(CMAKE_CXX_FLAGS_INIT "-fno-exceptions")
# Only when linking: this folder holds the WASM runtime but not clang's own headers.
# The stack is 1 MB, as the original's; running out of it stops the program.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-resource-dir \"${wasi_dir}/resource\" -Wl,-z,stack-size=1048576,--stack-first")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

set(CMAKE_CROSSCOMPILING_EMULATOR node "${CMAKE_CURRENT_LIST_DIR}/run.mjs")
