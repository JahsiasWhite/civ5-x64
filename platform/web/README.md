Code only the browser build uses.

| File | What it does |
|---|---|
| `sqlite_vfs.cpp` | SQLite's file layer. Files are read into memory. Databases are saved if the host allows it: Node saves them to disk, the page keeps them in memory. |
| `libc.c` | C library calls Lua needs that WASI lacks; they always fail |
| `wasi.js` | Loads a WASM program and answers its system calls; files are read-only unless the host can write and delete them |
| `run.mjs` | Runs a WASM program in Node, for `ctest` |
| `index.html`, `worker.js` | Page that runs the tests in workers. What they write stays in memory |
| `main.cpp` | What the page calls in the game |
| `renderer.cpp`, `renderer.js` | Draw the interface with WebGPU: the first reads the shaders from the player's `CivilizationV_DX11.exe` and fills in what they need, the second draws. States as on x64 (`f_008244d0`, `f_008247c0`) |
| `shaders.js` | Translates the game's compiled shaders to WebGPU's language |
| `game.html`, `game_worker.js` | The game's window, as large as the page, and the worker that runs the game. It builds the databases each time |
| `messages.js` | Turns the browser's events into Windows' messages |
| `cursor.js` | Shows the game's animated cursors (`*.ani`) |
| `files.js` | The installed game's files, read from the local server |
| `serve.mjs` | Local server for the page, the web build and the installed game; read-only, and only for this computer |

To watch for:
- `wchar_t` is 4 bytes here and 2 on Windows, so `GetText16` and similar need a fix.
- ICU's settings for WASI are in `icu/unicode/platform.h`.
- Only browsers with WebGPU, BC textures and filtered 32-bit float textures draw the game. In others it runs, and the page says so.
- The page draws with the game's shaders for level 10.0 hardware, and ignores the anti-aliasing setting. One picture pixel is one CSS pixel.
- 16-bit textures become 32-bit floats: WebGPU can't smooth them.
- The options list one resolution, the screen's, at 60 Hz: browsers don't tell more.
- Keys have no scan code in `messages.js`; nothing reads it yet.
- A program runs on one thread, and a sleep blocks it.
