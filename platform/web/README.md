Code only the browser build uses.

| File | What it does |
|---|---|
| `sqlite_vfs.cpp` | SQLite's file layer. Files are read into memory, so nothing is saved yet. |
| `libc.c` | C library calls Lua needs that WASI lacks; they always fail |
| `wasi.js` | Loads a WASM program and answers its system calls; files are read-only |
| `run.mjs` | Runs a WASM program in Node, for `ctest` |
| `index.html`, `worker.js` | Page that runs the database test and AI games, each in a worker |
| `serve.mjs` | Local server for the page. Also gives it the installed game's Lua files and ICU data. |

To watch for:
- `wchar_t` is 4 bytes here and 2 on Windows, so `GetText16` and similar need a fix.
- ICU's settings for WASI are in `icu/unicode/platform.h`.
- A program runs on one thread, and a sleep blocks it.
- The same seed plays the same game as x64 at first, but can drift apart after a few hundred turns.
  `pow` rounds differently in the two C libraries, and AI weights use it.
