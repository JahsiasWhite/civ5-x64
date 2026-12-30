# civ5-port

Native x64 and browser builds of Civilization V, made from the source in
[civ5-decomp](https://github.com/JahsiasWhite/civ5-decomp). Early days: the gameplay DLL
plays whole AI games with no graphics, and part of the database code runs. There is nothing to see yet.

You need your own copy of the game. No game files are, or will be, in this repo.

## Progress

| Piece | Decompiled | x64 | Web |
|---|---|---|---|
| Build setup | n/a | ✅ Working | ✅ Working |
| Database | 🟡 352 of 355 functions matched | 🟡 Queries run; XML loading not ported | 🟡 Same as x64; files kept in memory only |
| Localization | 🟡 73 of 339 functions have source | ⬜ Not started | ⬜ Not started |
| Gameplay DLL | Source released by Firaxis | 🟡 AI games run without graphics; no saves, text or Lua events | 🟡 Same as x64, in the browser too |
| Lua | Stock 5.1.5 | ✅ Working | ✅ Working |
| Engine | 🟡 About 14,100 of 19,200 functions have source | ⬜ Not started | ⬜ Not started |
| Renderer | Part of the engine | ⬜ Not started | ⬜ Not started |
| Audio, input, networking | Part of the engine | ⬜ Not started | ⬜ Not started |

## Build (x64, Windows)

Needs Git, Python, Ninja, LLVM and MinGW-w64 (x86_64) on `PATH`.

The gameplay DLL also needs the free Civilization V SDK (Steam, Tools). If it isn't found, set
`CIV5_SDK_DIR` to its folder. Without it, the DLL and Lua are skipped.

```powershell
git submodule update --init
python -m venv .venv
.venv\Scripts\pip install cmake
.venv\Scripts\Activate.ps1
cmake --preset win64
cmake --build --preset win64
ctest --preset win64
```

### Watch the AI play

With the game installed, `ctest` also plays 50 turns. If it isn't found next to the SDK, set
`CIV5_GAME_DIR`. To play longer, build the rules database from your install, then give the number
of turns, a seed and a map script:

```powershell
$game = "C:\Program Files (x86)\Steam\steamapps\common\Sid Meier's Civilization V"
```
```powershell
python tools\build_database.py $game build\rules.db
```
```powershell
build\win64\headless_game.exe build\rules.db "$game\Assets" 500 1 Pangaea
```

For the web build, replace the program with `node platform\web\run.mjs build\web\headless_game.wasm`.

## Build (web)

Also needs Node, `wasm-ld` (part of LLVM), and two downloads from
[wasi-sdk 34](https://github.com/WebAssembly/wasi-sdk/releases), unpacked in `~/.wasi-sdk/34`
(or the folder in `WASI_DIR`):

- the sysroot, as `wasi-sysroot-34.0/`
- `libclang_rt.builtins.a` for `wasm32-unknown-wasip1`, in `resource/lib/wasm32-unknown-wasip1/`

```powershell
cmake --preset web
cmake --build --preset web
ctest --preset web
node platform/web/serve.mjs
```

The last command serves a page at http://localhost:8010 that plays AI games on a map you pick. It
needs the game installed, and `ctest` run once to build the rules database.

## Layout

| Folder | What it holds |
|---|---|
| `decomp/` | civ5-decomp, pinned to a commit. Never edited here. |
| `overrides/` | Port versions of decomp files that don't work as they are ([list](overrides/README.md)) |
| `compat/` | Stand-ins for Visual C++ 2008 and Windows headers |
| `standins/` | Small replacements for engine parts the gameplay DLL needs ([list](standins/README.md)) |
| `platform/` | Code for one target only: `win64/`, `web/` |
| `third_party/` | SQLite, and Lua with 32-bit integers as in the game |
| `tools/` | Copies the SDK source into `build/` and fixes it for modern compilers; builds the rules database |
| `tests/` | Tests, run by `ctest` |

## Rules

- Use the decomp's file unless it can't work here. If it can't, add an override and list it.
- A fix that still matches the original bytes belongs in civ5-decomp.
- Shared code stays out of `platform/`.
- SDK source stays in `build/`. Never commit it.
