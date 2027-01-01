# civ5-x64

Civilization V as a native 64-bit Windows program, made from the source in
[civ5-decomp](https://github.com/JahsiasWhite/civ5-decomp).

**It can't be played yet.** The menus open, and a game started from them runs: you can give orders and end turns, and the other civilizations found cities, fight and trade. But no text is drawn, the map isn't either, and there is no sound.

You need your own copy of the game. No game files are, or will be, in this repo.

## Progress

| Piece | Decompiled | This port |
|---|---|---|
| Build setup | n/a | ✅ Working |
| Database | 🟡 355 of 356 functions matched | 🟡 Queries and XML loading work; builds the same databases as the game |
| Localization | 🟡 347 of 383 functions matched | 🟡 Gives the same text as the original DLL in all ten languages; dates are untested |
| Gameplay DLL | Source released by Firaxis | 🟡 Reads all the rules; starts a new game with a map, civilizations, city states and first units; plays turns; reads and saves map files; saves and loads single player games |
| Lua | 5.1.5 with small changes | 🟡 Runs map scripts with the rules, the texts and the gameplay DLL's own functions, and the scripts of the menus and of a running game; what needs the map's drawing, multiplayer or Steam is missing |
| Engine | 🟡 About 15,500 of 18,800 functions have source | 🟡 Only its steps to build the databases, start the gameplay DLL, start a new game, run its turns, save and load it, its Lua, files, `.fpk` archives, expansions and DLC, logs and `config.ini`, and to switch mods; opens the screens of the menus and of a game, and reads the fonts |
| Renderer | Part of the engine | 🟡 DirectX 11 draws the screens with the game's own shaders and textures, without text or the map |
| Window and input | Part of the engine | 🟡 Clicks open the screens, start a game and end its turns, and search and number boxes take typing; only in a window |
| Audio, networking | Part of the engine | ⬜ Not started |

## Build

Needs Git, Python, Ninja, LLVM and MinGW-w64 (x86_64) on `PATH`.

The gameplay DLL also needs the free Civilization V SDK (Steam, Tools). If it isn't found, set
`CIV5_SDK_DIR` to its folder. Without it, the DLL is skipped.

```powershell
git submodule update --init
python -m venv .venv
.venv\Scripts\pip install cmake
.venv\Scripts\Activate.ps1
cmake --preset win64
cmake --build --preset win64
ctest --preset win64
build\win64\civ5.exe
```

The last command opens the game's window. Its menus have no text yet, so it prints which screen is open. Closing it opens the game's question, whose buttons have no text either: press Ctrl+C in the terminal instead. `ctest` makes the databases it needs.

With the game installed, `ctest` also builds the rules and text databases, reads the map scripts' options, checks how a saved one counts as up to date, starts the gameplay DLL with them, starts a new game, plays 100 turns and ends it, saves a game, loads it and checks that it goes on the same, runs a map script, switches a scenario on and off, reads the fonts, lays out the main menu, clicks through its screens, starts two games from it and plays their turns, loads and saves every map, checks its packages and which files they replace, and checks the text code against
the original's answers. If the game isn't found, set `CIV5_GAME_DIR`; without it, the engine is skipped.

## Layout

| Folder | What it holds |
|---|---|
| `decomp/` | civ5-decomp, pinned to a commit. Never edited here. |
| `overrides/` | Port versions of decomp files that don't work as they are ([list](overrides/README.md)) |
| `compat/` | Stand-ins for Visual C++ 2008's headers |
| `platform/win64/` | The window and drawing with DirectX 11 |
| `platform/web/` | An experimental [browser build](platform/web/README.md) of the same code. The x64 build doesn't use it |
| `third_party/` | SQLite, Lua changed to work as the game's (32-bit integers, rounding, script names in errors), zlib 1.2.3 for saved games, and the parts of ICU 4.4 the game's text code uses |
| `tools/` | Copies the SDK source into `build/` and fixes it for modern compilers; builds the databases |
| `tests/` | Tests, run by `ctest` |

## Rules

- Do everything the way the game does. Never invent a format or a shortcut; what has no source is left out and listed in [GAPS.md](GAPS.md).
- Update `GAPS.md` with every change that fills or finds a gap.
- Use the decomp's file unless it can't work here. If it can't, add an override and list it.
- A fix that still matches the original bytes belongs in civ5-decomp.
- Shared code stays out of `platform/`.
- SDK source stays in `build/`. Never commit it.
