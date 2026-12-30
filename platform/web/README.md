Code only the browser build uses.

| File | What it does |
|---|---|
| `sqlite_vfs.cpp` | SQLite's file layer. Files are read into memory. Databases are saved if the host allows it: Node does, the page doesn't. |
| `libc.c` | C library calls Lua needs that WASI lacks; they always fail |
| `wasi.js` | Loads a WASM program and answers its system calls; files are read-only unless the host can write and delete them |
| `run.mjs` | Runs a WASM program in Node, for `ctest` |
| `index.html`, `worker.js` | Page that runs the database and gameplay DLL tests, each in a worker |
| `serve.mjs` | Local server for the page |

To watch for:
- `wchar_t` is 4 bytes here and 2 on Windows, so `GetText16` and similar need a fix.
- ICU's settings for WASI are in `icu/unicode/platform.h`.
- A program runs on one thread, and a sleep blocks it.
