# Stand-ins

What the gameplay DLL needs from engine libraries that aren't ported yet, written for this repo.

| File | Stands in for | Limits |
|---|---|---|
| `enums.cpp` | CvGameCoreDLLUtil enum streaming | |
| `fireworks.cpp` | FireWorks strings, streams, locks, logs, files | Logs go nowhere. Files can't be opened. The stream format for strings and changes isn't the game's, so its saves won't load. |
| `flua.cpp` | FLua | Only what the DLL links to |
| `headless_engine` | The engine itself | Every call does nothing and returns zero, apart from the few written out |
| `headless_game` | The engine's game setup and turn loop | AI players only, with default game options |
| `script_system` | The engine's Lua host | Runs map scripts. Events and hooks don't reach Lua. |
| `localization.cpp` | CvLocalization | Text is the key itself, and arguments are dropped |
| `worldbuilder.cpp` | CvWorldBuilderMap | Map files can't be loaded or saved |
