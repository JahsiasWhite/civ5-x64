# civ5-port

Native x64 and browser builds of Civilization V, made from the source in
[civ5-decomp](https://github.com/JahsiasWhite/civ5-decomp). Early days: only part of the
database code runs.

You need your own copy of the game. No game files are, or will be, in this repo.

## Progress

| Piece | Decompiled | x64 | Web |
|---|---|---|---|
| Build setup | n/a | ✅ Working | ⬜ Not started |
| Database | 🟡 348 of 355 functions matched | 🟡 Queries run; XML loading not ported | ⬜ Not started |
| Localization | 🟡 73 of 339 functions have source | ⬜ Not started | ⬜ Not started |
| Gameplay DLL | Source released by Firaxis | ⬜ Not started | ⬜ Not started |
| Engine | 🟡 About 14,100 of 19,200 functions have source | ⬜ Not started | ⬜ Not started |
| Renderer | Part of the engine | ⬜ Not started | ⬜ Not started |
| Audio, input, networking | Part of the engine | ⬜ Not started | ⬜ Not started |

✅ works and is tested · 🟡 partly done · ⬜ not started

A piece only counts as working once a test covers it. Update the table in the same commit.

## Build (x64, Windows)

Needs Git, Python, Ninja and MinGW-w64 (x86_64) on `PATH`.

```powershell
git submodule update --init
python -m venv .venv
.venv\Scripts\pip install cmake
.venv\Scripts\Activate.ps1
cmake --preset win64
cmake --build --preset win64
ctest --preset win64
```

## Layout

| Folder | What it holds |
|---|---|
| `decomp/` | civ5-decomp, pinned to a commit. Never edited here. |
| `overrides/` | Port versions of decomp files that don't work as they are ([list](overrides/README.md)) |
| `compat/` | Stand-ins for Visual C++ 2008 library headers |
| `platform/` | Code for one target only: `win64/`, `web/` |
| `third_party/` | Stock libraries |
| `tests/` | Tests, run by `ctest` |

## Rules

- Use the decomp's file unless it can't work here. If it can't, add an override and list it.
- A fix that still matches the original bytes belongs in civ5-decomp.
- Shared code stays out of `platform/`.
