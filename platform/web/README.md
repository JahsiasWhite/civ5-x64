Code only the browser build uses.

| File | What it does |
|---|---|
| `sqlite_vfs.cpp` | SQLite's file layer. Files are read into memory. Databases are saved if the host allows it: Node saves them to disk, the page keeps them in memory. |
| `libc.c` | C library calls Lua needs that WASI lacks; they always fail |
| `wasi.js` | Loads a WASM program and answers its system calls; files are read-only unless the host can write and delete them |
| `run.mjs` | Runs a WASM program in Node, for `ctest` |
| `index.html`, `worker.js` | Page that runs the tests in workers. What they write stays in memory |
| `files.js` | The installed game's files, read from the local server |
| `serve.mjs` | Local server for the page, the web build and the installed game; read-only, and only for this computer |

To watch for:
- `wchar_t` is 4 bytes here and 2 on Windows, so `GetText16` and similar need a fix.
- ICU's settings for WASI are in `icu/unicode/platform.h`.
- A program runs on one thread, and a sleep blocks it.
