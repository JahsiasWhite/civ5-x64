# civ5-port

Native x64 and browser builds of Civilization V, made from the source in
[civ5-decomp](https://github.com/JahsiasWhite/civ5-decomp). Early days: the gameplay DLL
plays whole AI games with no graphics, and part of the database code runs. There is nothing to see yet.

You need your own copy of the game. No game files are, or will be, in this repo.

## Progress

| Piece | Decompiled | x64 | Web |
|---|---|---|---|
| Build setup | n/a | ✅ Working | ✅ Working |
| Database | 🟡 352 of 355 functions matched | 🟡 Queries and XML loading work; builds the same databases as the game, except art and map lists | 🟡 Same as x64 |
| Localization | 🟡 73 of 339 functions have source; the rest is rewritten here from the original | 🟡 Gives the same text as the original DLL in all ten languages; no dates yet | 🟡 Same as x64 |
| Gameplay DLL | Source released by Firaxis | 🟡 AI games run without graphics; no saves or Lua events | 🟡 Same as x64, in the browser too |
| Lua | Stock 5.1.5 | ✅ Working | ✅ Working |
| Engine | 🟡 About 14,100 of 19,200 functions have source | 🟡 Only its steps to build the databases | 🟡 Same as x64 |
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

With the game installed, `ctest` also plays 50 turns and checks the text code against the original's answers. If it isn't found next to the SDK, set
`CIV5_GAME_DIR`. To play longer, build the rules and text databases from your install (`ctest` does it too), then give the
number of turns, a seed and a map script:

```powershell
$game = "C:\Program Files (x86)\Steam\steamapps\common\Sid Meier's Civilization V"
```
```powershell
$db = "build\win64\databases"
```
```powershell
build\win64\build_databases.exe $game $db
```
```powershell
build\win64\headless_game.exe $db\Civ5DebugDatabase.db $db\Localization-Merged.db $game 500 1 Pangaea
```

For the web build, use `node platform\web\run.mjs build\web\<program>.wasm` for each program.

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
needs the game installed, and `ctest` run once to build the databases.

## Layout

| Folder | What it holds |
|---|---|
| `decomp/` | civ5-decomp, pinned to a commit. Never edited here. |
| `overrides/` | Port versions of decomp files that don't work as they are ([list](overrides/README.md)) |
| `compat/` | Stand-ins for Visual C++ 2008 and Windows headers |
| `standins/` | Small replacements for engine parts the gameplay DLL needs ([list](standins/README.md)) |
| `platform/` | Code for one target only: `win64/`, `web/` |
| `third_party/` | SQLite, Lua with 32-bit integers as in the game, and the parts of ICU 4.4 the game's text code uses |
| `tools/` | Copies the SDK source into `build/` and fixes it for modern compilers; builds the databases |
| `tests/` | Tests, run by `ctest` |

## Rules

- Do everything the way the game does. Never invent a format or a shortcut.
- Use the decomp's file unless it can't work here. If it can't, add an override and list it.
- A fix that still matches the original bytes belongs in civ5-decomp.
- Shared code stays out of `platform/`.
- SDK source stays in `build/`. Never commit it.
