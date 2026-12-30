# x64 Windows with clang, using MinGW-w64's headers and libraries.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

find_program(MINGW_GXX x86_64-w64-mingw32-g++ REQUIRED)
execute_process(COMMAND "${MINGW_GXX}" -print-libgcc-file-name
  OUTPUT_VARIABLE libgcc OUTPUT_STRIP_TRAILING_WHITESPACE)
# <root>/lib/gcc/<target>/<version>/libgcc.a
get_filename_component(mingw_root "${libgcc}/../../../../.." ABSOLUTE)

find_program(CLANG clang PATHS "$ENV{ProgramFiles}/LLVM/bin" REQUIRED)
get_filename_component(llvm_bin "${CLANG}" DIRECTORY)
find_program(CLANGXX clang++ HINTS "${llvm_bin}" REQUIRED)

set(CMAKE_C_COMPILER "${CLANG}")
set(CMAKE_CXX_COMPILER "${CLANGXX}")
set(CMAKE_C_COMPILER_TARGET x86_64-w64-windows-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-w64-windows-gnu)
set(CMAKE_SYSROOT "${mingw_root}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static -pthread")
