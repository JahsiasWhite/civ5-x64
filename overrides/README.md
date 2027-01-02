# Overrides

`overrides/<module>/f_<addr>.cpp` replaces the decomp file for that address.
`overrides/include/` comes before the decomp's headers.

| File | Why | Fix in civ5-decomp? |
|---|---|---|
| `include/Database/Results.h` | `operator new` took `unsigned int`; x64 needs `size_t` | Yes |
| `include/Database/Connection.h` | Lets `PrepareCommand` use the private handle; statement pointers are pointers | Maybe |
| `db/f_10001190` | `TotalChanges` calls `sqlite3_changes`, the count of the last statement; the decomp has `sqlite3_total_changes` | Yes, wrong name |
| `db/f_100013d0` | SQLite memory pools are the DLL's own globals; only the lookaside setting is kept | No |
| `db/f_10002420` | Hash was declared under another class name; now 32-bit on every target | Name only |
| `db/f_10002900` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10002c20` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10002ce0` | Hardcoded 32-bit offset to the logger | Yes |
| `db/f_10003470` | Not decompiled yet. It's SQLite's busy handler | Yes, needs a match |
| `db/f_100034e0` | The decomp calls `sqlite3_trace` here; the original calls `sqlite3_busy_handler` | Yes, wrong name |
| `db/f_100039b0` | Called `SetCommand` through a stand-in class | Yes |
| `db/f_10006fe0` | Defined on a stand-in class | Yes |
| `include/Database/SingleResult.h` | Included the decomp's `Results.h`, not the override | No |
| `db/f_10005c90`, `db/f_10006070` | Kept statement pointers in an `int` | Yes |
| `db/f_100062e0`, `db/f_100063c0` | Kept the SQLite handle in an `int` | Yes |
| `db/f_10006740`, `db/f_10006770` | The decomp has `sqlite3_reset` and `sqlite3_clear_bindings` the wrong way round; so has `f_10006070` | Yes, wrong names |
| `db/f_100068e0` | Wide characters are 4 bytes on the web | No |
| `db/f_10006ea0` | Defined on a stand-in class | Yes |
| `db/f_10007520` | `~Results` is inline in the decomp; the gameplay DLL links to it | No |
| `include/Database/XMLSerializer.h`, `include/Database/ResultsCache.h` | No constructors; `Connection` meant the wrong thing to other compilers | Maybe |
| `include/Xml*.h`, `include/Unk_10078b*.h`, `db/xml_handles` | The XML reader's nodes and handles had fixed 32-bit layouts, and a stand-in class for each function | No |
| `db/xml_tables`, `db/xml_serializer` | Character tables, constructors and helpers that have no source yet | Yes, needs a match |
| `include/LuaApi.h` | Lengths were `unsigned int`; x64 needs `size_t` | Maybe |
| `include/Database/Lua.h` | Declares every function of the class | Yes |
| `db/f_1000b4c0` | Made room for a 32-bit pointer | Yes |
| `db/lua_tables` | `GameInfo`'s Lua functions that have no source yet | Yes, needs a match |
| `db/other_names` | Functions some files call under another name | No |
| `db/sqlite_glue` | SQLite internals the DLL calls directly | No |

`overrides/exe/` holds the engine's steps to build its databases, and its Lua.

| File | What it holds |
|---|---|
| `packages` | The packages in `Assets/DLC`: their manifests, the check for the game's own (`f_00625440`, `f_00623370`, `f_00623630`), the files and interfaces they add to the engine's list (`f_00624b60`, `f_00624860`, `f_00628a20`, `f_00629290`), spoken languages (`f_00494510`) and the files of mods (part of `f_007b47c0`) |
| `rules_database` | The rules: the art files, landmarks and the engine's list of files (`f_004a6bf0`, the decomp's, and `f_004a7110`), whether a saved database is up to date (`f_004a7980`), then what the packages add (`f_004a5f70`) |
| `art_xml` | The engine's handles on XML documents, for the decomp's `f_004a4ff0`, `f_004a5100`, `f_004a5200` and `f_004a5410`, and the mistakes in the text that make the engine refuse a document (`f_0047b2f0`) |
| `unit_art` | How units look and fight; the decomp's files keep pointers in 32 bits and use parts of Visual C++'s library (`f_004a8380`, `f_004a8b70`, `f_004a9490`, `f_004a99a0`, `f_004ab6d0`, `f_004aba00`, `f_00626ac0`) |
| `f_0047b130` | Reads numbers like `0.5f`, which the game's files have; the web's streams reject them |
| `f_0047b0c0`, `f_0047b1a0`, `f_0047b210`, `f_0047b280` | Text that isn't a bool or a number leaves the value as it was; newer libraries set it to 0 |
| `mods` | The mods' database: opening and creating it (`f_00407f90`, `f_00408490`, `f_00408610`), the folders with mods (`f_007b0420`; `0040f110`, `0040f200`, `0040f2b0`, `004101c0`, `00410240`, `004105e0` and `0041a3a0` in `f_0040f2b0`; `00417600` was read from the original) and part of the start (`f_007b2970`). The tables' script (`00a148f0`) was read from the original |
| `mod_queries` | What mods need and don't go with (`f_0040aa50`, `f_0040b980`); their order and their packages (`0040abc0`, `0040b1b0`, `0040b9e0`, `0040be80`) were read from the original |
| `mod_actions` | What the mods' database tells about mods (`f_00408070` to `f_00409170`, `f_00411f00`, `f_00413fa0`, `f_007b46f0`), their saved values (`f_00408170`, `f_00408280`) and actions (`f_007b6880`, `f_007b6a20`, `f_007b6ad0`, `f_007b6d00`, `f_007b6de0`); `00408740`, `00408d50`, `0040fda0` and `00414980` were read from the original |
| `mod_switching` | Switching packages and mods on and off (`f_007b47c0`, `f_007b55c0`, `f_007b5530`, `f_007b6480`, `f_007b6620`, `f_007b1220`) |
| `lua_modding` | The `Modding` library (`f_0076a770`, `f_00766510`, `f_00768e10`, `f_0076afa0` and the files of its functions) |
| `text_databases` | One text database for the base game and for each package, then all of them merged; those that are up to date stay (`f_004b3080`, `f_004b33d0`, `f_004b2940`) |
| `lua_host` | The main Lua state, and a thread with its own globals for each script; what the interface's scripts may use (`f_00777b00`) |
| `map_scripts` | Runs each map script to read its name, options and needed packages (`f_007b05c0`, `f_007af9e0`, `f_007aedc0`, `f_004d6730`) |
| `lua_errors` | The script log, and calls that keep errors in; the decomp keeps pointers in 32 bits (`f_0086a120`, `f_0086a180`, `f_0086ac00`, `f_0077cb70`) |
| `lua_include` | Running script files, and `include` (`f_0086a750`) |
| `lua_database`, `f_006e41d0` | `GameInfo`, `GameDefines` and `DB` |
| `lua_events` | `LuaEvents` and `GameEvents`; the functions that have no source yet |
| `lua_game_core` | How scripts get the gameplay DLL's own functions (`f_007586d0`, `007583e0`) |
| `lua_locale` | `Locale` (`f_00763ec0`, `f_007623d0`) |
| `interface` | The interface's styles, colours and screens (`f_006282a0`, `f_00627550`, `f_00681aa0`, `f_006855a0`, `f_006799f0`, `f_00679100`, part of `f_0067a690`) and finding controls by their path (`f_00679750`, `f_0067e150`) |
| `app` | Starts what the menus need, and runs them: the window's messages before the interface gets them, and a frame: `f_0049d0d0`, `f_0049c160`, the start of `f_00687920`, parts of `f_0049e690`, `f_00492b60` and `004d3cc0` (in `f_004cecc0`). `0049f600` has no source and was read from the original. The window itself is in `platform/` |
| `interface_scripts` | The interface's scripts: when they run, and what they do with their screen, `UIManager` and `TTManager` (`f_00675a80`, `f_00675d10`, `f_006773a0`, `f_006774f0`, `f_006786e0`, `f_00679870`, `f_00679e80`, `f_0067a690`, `f_00678680`, `f_0067cd80`, `f_0067d840`). Read from the original: `00677550`, `00679f30`, `00679ff0`, `0067ac70` |
| `interface_sort.h` | VS2008's `std::sort` for `SortChildren` (`f_0069a7c0`), read from the original |
| `interface_lua` | What scripts do with controls (`f_00674bf0`, `f_00674dc0`, `f_00692a70`, `f_0069ff40`, `f_006afd30`). Read from the original: `00674d00`, `00678f00` and the functions they register |
| `lua_map` | Where a hex is in the grid and in the world, for scripts, and the global `LookUpControl` (`f_005d6720`, `f_0067e6b0`). Without the map's heights |
| `interface_events` | `Events` (`f_006e07f0`, `f_006238a0`, `f_0049ca00`, `f_0049d900`, `f_0049c5c0`, `f_004958b0`, `f_006dcca0`, `f_006ebe10`). Read from the original: the functions of each event |
| `interface_libs` | `Path`, `Network`, `Matchmaking`, `Steam`, `ContentManager`, the volumes and the interface's enums (`f_00771830`, `f_0076df00`, `f_007787f0`, `f_00779900`, `f_00779e00`, `f_00790db0`). Read from the original: the functions they register |
| `interface_controls` | What the XML of each control says, and where it goes: boxes, images, labels, stacks, grids, buttons, check boxes, bars, sliders, scroll panels, pull-downs, edit boxes and animations (`f_0069f8a0`, `f_00699b10`, `f_006a59c0`, `f_006a7f20`, `f_006b8680`, `f_00695c80`, `f_006b8e30`, `f_006b4fe0`, `f_00695150`, `f_006b24f0`, `f_006b48c0`, `f_006b39a0`, `f_006af960`, `f_006aed70`, `f_006adb60`, `f_006ad840`, `f_006ad8b0`, `f_006a0790`, `f_006a92f0`, `f_006a8f90`, `f_0068c2b0`, …). Animations moving and starting again: `f_0068b500`, `f_0068bf80`, `f_00699cf0`, `f_006a0300`, and `0068bf30`, `00699d40`, `0068b680`, `0068b6f0`, `0068b750` in `f_0068b380`; `0068ce10` in `f_0068cb20`. Pull-down entries: `f_006afd30`. Radio groups: `f_006b0cd0`, `f_006b0c80`. Lines: `f_006aadb0`, `f_006aa8c0`, and `006ab580`, `006ab600`, `006ab750` in `f_006a82b0`. World anchors: `f_006c67d0`, `f_006c5c50`, `f_006c55c0`, `f_006c6780`, `f_005d6fc0`, and `006c5d70` in `f_006b24f0` |
| `interface_fonts` | Fonts: `f_0067cb50`, `f_005617f0`, `f_00560d60`, `f_005610d0`, `f_005614e0`, `f_00560c00`, `f_00560c90`, `f_005608f0`, `f_00560650`, `f_005607d0` (with `00560860`). The decomp's files declare the font as 32-bit memory |
| `interface_drawing` | Drawing pictures, grids and lines into batches and queues: `f_006c3690` to `f_006c4a70`, and what they and the grids call (`f_00688820`, `f_00688850`, `f_00688ce0`, `f_006888e0`, `f_00688ab0`, `f_00688e80`, `f_00689260`, `f_00688990`, `f_00688b80`, `f_00688f10`, `f_00689340`, `f_00832e00`, `f_0082ca50`, `f_0082bca0`, `f_00829330`, `f_008293c0`, `f_0082a900`). The decomp's files declare everything as 32-bit memory. `00689010` was read from the original |
| `interface_shaders` | Where the interface's shaders are in the original, its samplers and its shapes, for both renderers (`f_007e6640`, `f_007e4ff0`, `f_007e4a90`, `f_007e5b50`, `f_008218d0`, `f_008247c0`, `f_0067d270`, `f_006a5300`) |
| `interface_control_drawing` | Drawing the controls and what is in them: the outlines of `UIManager:SetDrawControlBounds` (`f_0067d4b0`), `f_0069ac40`, `f_0069ad50`, `f_0069b100`, `f_0069b1b0`, `f_00697e90`, `f_006a9520`, `f_006925b0`, `f_006b79d0`, `f_006a1620`, `f_006a6910`, `f_006a6ed0`, `f_006a50e0`, `f_006b53f0`, `f_006b2780`, `f_006ae180`, `f_006ae370`, `f_006ae530`, `f_006ae720`, `f_006aa900`, `f_006aaab0`, `006aaa20` and `006aabf0` in `f_006a82b0`, `f_0068cc10`, `f_0068cd40`, `0068cca0` and `0068cf60` in `f_0068b380`, `f_006c4f10`, `f_006a8190`, … `0069ae00`, `0069afb0`, `006b2d40` and `006b30c0` have no source and were read from the original |
| `interface_frame` | A frame of the interface, in order, and the shaders' numbers for the cameras: `f_00682d80`, `f_006a56c0`, `f_0067c9f0`. The decomp's files write into 32-bit memory |
| `texture_files` | Texture files: `f_0082f580`, its table at `0082e750`, and `f_0082eb40` |
| `cursor_picture` | The pictures of an animated cursor for 3D screens: `f_00664730`. It refuses files whose sizes don't fit; the original doesn't look |
| `interface_input` | What controls do with the mouse and the keyboard: `f_0069d850`, `f_0069ab30`, `f_00699110`, `f_00699d80`, `f_0069aaa0`, `f_0069aaf0`, `f_0069ab10`, `f_00694c70`, `f_00694880`, `f_00694d80`, `f_00695f20`, `f_00696ce0`, `f_006968b0`, `f_006b5b50`, `f_006b7830`, `f_006b3a90`, `f_006ad800`, `f_006adf40`, `f_006adb20`, `f_00683a30`, `f_00682b40`, `f_006957e0`, `f_006b01c0`, `f_006b01e0`, `f_006b4d20`, `f_006b6200`, `f_006950a0`, `f_00695220`, `f_00694f10`, `00693c60` and `00693cf0` in `f_0068b380`, `006b07a0` in `f_006a82b0`, `f_006c4f10`, part of `f_00681d00`, and the mouse's picture on 3D screens (`f_00685a30`, `f_00688560`, `f_006867f0`, part of `f_0067cca0`). `00686ab0` and `0067f980` have no source and were read from the original |
| `interface_tips` | The tip beside the mouse, and what scripts and `ToolTipType` make them from: `f_0067bba0`, `f_0067bf20`, `f_0067bf80`, `f_0067c000`, `f_0067c060`, `f_0067c1b0`, `f_0067c520`, `f_0067c5e0`, `f_0067c6b0`, `f_0067b2a0`, `f_0067b2d0`, `f_0067b2f0`, `f_006991f0`, `f_00699e70`, `f_00699950`, `f_0069a090`. The port keeps names where the original keeps their checksums |

Known differences:
- What scripts do with controls, screens, `UIManager`, tips, `Events`, `OptionsManager`, `PreGame` and the small libraries was compared with the original's code. Not compared:
  - Controls: text methods and `LocalizeAndSet…`, as text has no size yet.
  - Screens: `LoadNewContext`, `Reload` and `DoDeferredLoad`.
  - `PreGame`: `SetLoadFileName`, `GetFileHeader`, `ReadActiveSlotCountFromSaveGame`, `Reset`, `RandomizeMapSeed`, `SetDLCAllowed`.
  - `Modding`: `CanLoadSavedGame`, `CanLoadReplay`, `GetSavedGameRequirements`, `GetReplayRequirements`.
  - `UI`: all but `CompareFileTime` and the functions that only give a setting.
  - `Network`, `Matchmaking`, `Steam` and `ContentManager`: what needs a network game, Steam or installed packages.
- Scripts find nil for these methods: `SetTextureHandle`, `SetPlot`, `SetMapSize`, `ContextPtr`'s `DestroyChild`, `SetForceIME`, `SetForceNonIME`,
  `UIManager`'s for the strategic view's grid, fonts, printing and reloading, and `Locale.IsUTF8`, which in the original never ends for most texts.
- `Events`: the original holds back the gameplay events while a network game asks it to (`0049f600`). `FrontEndPopup` with 256 characters or more reads past its buffer there; the port cuts the text.
- Scripts find nil for functions that aren't ported. Missing in the menus: the Hall of Fame's list (`UI.GetHallofFameData`), deleting saves and replays,
  hosting, finding and joining multiplayer games, chat, Steam's overlay and cloud saves, and mod downloads.
  In a game: `UI`'s functions listed in section 4 of `GAPS.md`.
- The last game's settings are read from the player's `config.ini` and `cache/Civ5UserHistoryDatabase.db` (`f_00496cc0`, `f_004b94f0`), but not kept (`f_00494fd0`, `f_004b84f0`). An unknown victory type is skipped; the original writes outside its list. `LoadPreGameSettings` wasn't run against the original's code.
- Steam, the network and sound are absent: their functions answer as the original does without them.
- The graphics options' defaults depend on the card, as in the original (`f_004b41e0`). Where nothing draws, and on the web, they are the lowest and `IsAALevelSupported` says no.
- What the options and languages are set to lasts until the program ends; the player's files are only read.
- The languages at the start come from `config.ini` (`f_004949a0`, `f_00493590`). Without Steam, its language counts as English, as in the original.
- Changing the language chooses whether the larger font is used (`f_0067cb50`), but nothing draws with it yet.
- `PreGame.GetLeaderPackageTextKey` gives back its argument, as in the original, which makes the key but doesn't return it.
- The rules database is built again each time, as in the original: it counts the map scripts among the files to check but never saves them.
- Gameplay XML that can't be read is logged. The original makes this message but never logs it.
- `columns StrategicViewType, TileType are not unique` is logged once: the game's file lists the barbarian spearman twice.
- `no such table: ContentPackage.LocalizedText` is logged for each of the three map packs, which have no text. The original logs it too.
- The last bit of a decimal number can differ if it has more than 16 digits. No game file has one that does.
- The engine opens every installed package, mod packs too. The database tool and most tests only open the game's own; `build_databases … all` opens every one.
- Which packages are on is up to the program: in the game it depends on what the player owns, which Steam tells it.
- Package names are always the English ones.
- `Manager::Draw` goes through everything that is shown, with the same results as the original's code, and the port draws it.
  It leaves out the mouse's 3D picture (`f_00682ba0`), a screen that only a running game has, the icons for yields, and the exception for an `Advisors` screen. What points to the right and up can differ in the last bits, as Microsoft's library rounds differently.
- Text (`006bf2a0`) isn't drawn, only what is in it: this has no source.
- Nothing sets the cameras for what is drawn in the world yet.
- Nothing sets how full a texture bar is yet.
- Texture files with a `DX10` header, cubes, solid textures and 16-bit colours aren't read. The original reads 16-bit colours as 32-bit ones, past the end of the file.
- Textures stay loaded as long as the interface; the original drops those that nothing uses.
- Labels have no size yet, as `006bdb20` (builds text) has no source, so a stack that holds labels is too small,
  and a button that is only text can't be clicked.
- Fonts are read but not used yet. Their pictures are split into an index and its tiles; only the size of the tiles' picture is read.
- `ReplayMap` is left out and counted. A `Meter` keeps its value, texture and colours, but its ring isn't drawn.
- `UIManager.GetNumPointers` is always 0: touch isn't ported.
- In a running game, the scripts that need the map's drawing stop (see `GAPS.md`), there are no unit flags or city banners, and which tutorial messages were seen or reset is forgotten when the program ends.
- World anchors follow `Manager::SetWorldCamera`, but nothing calls it yet, and they can't be put on a hex (`f_006c5c90`). An anchor exactly between two pixels can be one pixel off, as Microsoft's library rounds differently.
- `Manager::HandleMessage` (`00686ab0`) takes the window's messages. It has no source in civ5-decomp, so check it again when it does.
  Run against the original's code, the mouse, held keys, modals, screens, dragging and what the mouse enters and leaves gave the same results. Not sure or not there:
  - Left out: East Asian typing, handlers that other parts of the engine put before the controls,
    telling the engine which key went up, and that an `Advisors` screen doesn't block the others while a setting is on that isn't identified.
  - Not compared: controls that leave the lists while they are told that the mouse enters or leaves.
  - Let-go mouse buttons are sent at the start of `Manager::Update`. The original sends them in `0049f600` just before it.
- The window (`App`, `platform/`). Not ported: the whole screen and no frame (they need the graphics), Print Screen, East Asian typing and looking for new graphics hardware (`CheckDevice`).
  Only one program runs at a time, and the original counts (`f_004a1050`). Steam's own restart is left out.
  The mouse's pictures (`f_00686250`, `f_0067cca0`) are read when they are first shown; the original reads all at its start.
  Sticky Keys and Mouse Keys are off while the game is in front (`f_0046a480`). The original reads them again when they are already off, so they stay off after it ends; the port puts the player's back.
  The original also does this when the player logs off and on, but never asks Windows to tell it.
- Edit boxes take typing, read from the original, but a click or key can't move the cursor to a place in the text, as that needs its size. Clicks make no sound.
- A tip that is only text is too small, as text has no size yet.
- With `DebugPanel = 1` in `config.ini`, screens are read again when their files change (`f_00678680`). The port looks at the files' times instead of asking Windows to tell it. The debug panel itself isn't ported.
- A control that goes away is forgotten by the lists of what is under the mouse and of modals; in the original only buttons do that, and only for one list.
- A pull-down, or an entry of one, without a button is logged; the original shows a message box, and crashes if the pull-down has none.
- The interface follows a change of the window's size (`Manager::SetScreenSize`, the end of `00681580`). Only the browser's changes while the game runs.
- In the original, a control that asked twice to follow the window's size is still called after it is gone. The port forgets it.
- These have no source in civ5-decomp; the port's versions were read from the original. All but `00681580` and `00674f90` were also run against its code, with the same results:
  `0044ce60`, `0067c630`, `00681580` (its end), `00674f90`, `00695240`, `0069a930`, `0067f980`, `00686ab0` (see above), `0069b350`, `006aaf10`, `006aeea0`, `006b4380`, `006b6270`, `006b6fd0`, `006b75c0`, `006bcc60`, `006c5730`
- Switching mods leaves out what needs parts that aren't ported: loading graphics and sound (spoken languages too) again, the setup of a game, and `modding.log` (messages go to the program's log). The program is told when to close the game, load the interface and have the gameplay DLL read the rules.
- The action `ExecuteScript` is only logged. Packed mods (`.civ5mod`) are noticed but not unpacked.
- `Modding` has no functions for Steam's downloads, deleting mods, `ActivateModsAndDLCForReplay` or `ActivateAllowedDLC`.
- Opening a mod's saved values for the first time from Lua crashes the original if the mod has `OnCreateModUserData` actions. Here they aren't run.
- Scripts don't get `ArtInfo`, `FLua`, the memory functions, or some of the `Locale` functions. The interface's stricter set of globals isn't there either.

`overrides/loc/` and `include/Localization/` replace what doesn't work outside 32-bit Visual C++.

| File | Why | Fix in civ5-decomp? |
|---|---|---|
| `include/Localization/*` | 32-bit layouts and sizes; the SDK's header asks for `size_t` versions | No |
| `loc/f_1000ac20` | The decomp cuts the text query off at 255 characters; the original has 316 | Yes |
| `loc/f_100012c0` | Not decompiled yet. It picks a form by gender | Yes, needs a match |
| `loc/f_10001fc0`, `loc/f_10002060`, `loc/f_1000b060`, `loc/f_1000e840`, `loc/f_1000ead0` | 32-bit layouts, stand-in classes or Windows calls | No |
| `loc/language`, `loc/set_plurality`, `loc/globals` | Small getters and the library's variables | No |

Known difference: dates are untested.

`overrides/gamecore/` holds what the gameplay DLL gets from Firaxis's libraries, read from the original.

| File | What it holds |
|---|---|
| `fireworks` | FireWorks: memory, locks, strings, streams, change tracking |
| `flua` | FLua: errors, values and tables |
| `util` | How enums are saved and named |
| `world_builder_map` | Map files: loading versions 0 to 12, saving, scenarios and mod data |
| `engine_heap` | The temporary heap the engine lends the DLL |
| `engine_files` | The engine's file system |
| `engine_catalog` | The engine's lists of files, their order, archives (`.fpk`), and the base game's start of both. The engine's code uses it too |
| `engine_logs` | The engine's logs |
| `engine_config` | Settings files such as `config.ini`: reading, defaults and saving |
| `engine_settings` | The player's folder, and what is taken from `config.ini`: logging, the temporary heap's size, and whether loose files come first |
| `game_core` | The engine's start of the gameplay DLL (the end of `f_007b2d50`), with its settings from `config.ini` |
| `app_start` | Starts the gameplay DLL for a program with the interface (`App`), and gives its scripts what a game needs (`f_00758450`) |
| `lua_ui` | `UI`: what the menus' scripts ask the engine (`00760d50`) |
| `lua_ui_game` | `UI` in a running game: selected units and cities, popups, deals, leaders and the tutorial |
| `lua_network` | `Network` in a running game: the player's orders |
| `interface_state.h`, `screen_events.h` | What those ask `engine_interface`, and events for the screens |
| `lua_options` | `OptionsManager`: the player's options (`00771380`, `f_004b41e0`, `004b50d0`, `004b61a0`) |
| `lua_pregame` | `PreGame`: the choices for the next game (`00775880`), and the last game's (`f_00496cc0`, `f_004b94f0`) |
| `engine_utility` | What the DLL asks of the engine (`CvEngineUtilityImpl`) |
| `engine_interface` | The interface's object for the DLL (`CvUserInterfaceImpl`): selected units and cities, popups, notifications, counters, what needs redrawing, and which leader is talking |
| `game_starter` | Starting a new single player game (`CvInitMgr`): random settings, players, civilizations and city states, then the DLL's own start |
| `turn_state` | Who has ended their turn, and the player's commands to the DLL, for one player |
| `game_view` | One frame of a running game: when the DLL updates and when the turn ends; leaving the game |
| `game_saver` | Saving and loading a game, quick saves and automatic saves, and the replay of a finished game |
| `lua_saves` | `UI` and `Modding`: saving, loading, copying and checking saves, a replay's details, and saving the map (`f_0075dbf0`, `f_0075c6f0`, `f_0075fc80`, `f_00766510`) |
| `hall_of_fame` | Adding a finished game to `HallOfFameDatabase.db` |
| `save_header` | The start of a saved game, versions 1 to 8, and of a replay (`f_00796f20`) |
| `save_stream` | The packed part of a saved game |
| `engine_ref.h` | Holds one of the DLL's objects |
| `engine_script_system` | The DLL's way into the engine's Lua, and its calls to `GameEvents` |
| `not_ported.h` | Stops the program where the original isn't ported, and counts the messages to the interface and graphics that nobody gets |

Known differences:
- The game has no maps in versions 0 to 5 and 8, so loading those is untested.
- Only logging, `LooseFilesOverridePAK`, `ValidateGameDatabase`, the two heap sizes, and what the start of the gameplay DLL reads are taken from `config.ini`. Only the window's program reads the player's file.
- The temporary heap always gets the largest size; the engine uses the smallest if leader textures are reduced (`LeaderTextureReduction`), which depends on the graphics card.
- The gameplay DLL is built in, so nothing looks for its file, and it can't be swapped for a mod's.
- `EnableGameCoreThreading` is read, but the DLL runs on the caller's thread.
- About 30 of the DLL's calls to the engine and 30 to the interface aren't ported, and stop the program.
- Messages to the graphics go nowhere; the tests list them. Those to the interface do the same in a program without it.
- `WhosWinningPopup.lua` takes two of the game's own random numbers each time it opens. Without the interface it isn't shown, so from then on a game differs from the original's.
- A talking leader's screen opens (`f_004bb200`), without the leader. The game waits, as the original's does, until the leader is left.
- A game's options are the defaults of `UserSettings.ini`. Only the menus read the player's file.
- The menus only load a save whose packages and mods are the active ones: what switches them (`007b58f0`) has no source in civ5-decomp. Any other save, one from before version 262624, and a network game are refused, and the program's log says so.
- Loading a saved setup without a game stops the program.
- Saves with mods are untested, and need the mod's own gameplay DLL if they were made with one.
- Leaving a game doesn't bring back the choices of the last setup.
- A save isn't put off while a fight is shown, as no fight is.
- Loading a second game in one run can change what the other civilizations do: the DLL keeps the last game's battle stances. That is its own code, not the port's.
- None of the port's saves or replays have been opened in the original.
- Steam is never there, so no achievements, statistics or leaderboards, as in the original without Steam.
- A new game starts as on the machine of its one player. Nothing is sent to other machines, and the player's name isn't read from Steam.
- Starting a game from a map file, with random settings or as a scenario is untested.
- Neither a new game nor its turns have been compared with the original's with the same seeds.
- There is no sound, so sounds have no numbers (-1), as in the engine without its sound system.
- The version is the program's to give; without one it is `UNKNOWN_VERSION`, as in the engine.
- Nothing is shown or logged when a file can't be opened.
- An archive that is cut off is refused whole; the engine keeps what it read.
- Nothing reads the graphics setting for low leader textures yet; the program gives it.
- Text is formatted by the compiler's own library, which can round a decimal number differently.

Not ported: big-endian files (big-endian archives are), reading ahead, and `FPK7` archives, which the game has none of.
