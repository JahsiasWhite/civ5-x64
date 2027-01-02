# Gaps

Made on 2027-01-01 from the addresses and comments in `overrides/` and `platform/`. Code that cites no address could be missing here.
`decomp/` is at `993e0802`, the newest then. Update this file with every change that fills or finds a gap.
A function's source can be in another function's file: look in `decomp/modules/exe/symbols/` too, not just for `f_<address>.cpp`. A few are in `src/core/`, `src/fsba/` and `src/job/`; their comments give 2014 addresses.

## 1. Stand-ins and things whose meaning isn't known

| What | Where | Source in civ5-decomp |
|---|---|---|
| At the first start the graphics options are those of an unknown graphics card. Their defaults in the options menu do depend on the card | `lua_options.cpp` | `004b50d0`: none |
| Resetting the graphics options leaves out the level of reflections, which no script can read | `lua_options.cpp` | `f_004b41e0`: in `decomp/` |
| The tablet interface is always off, all other packages are on. In the game Steam decides | `app.cpp` | Needs Steam |
| The rules come from a saved database; the original makes them again | `app.cpp` | `f_0049e690`, `f_00492b60`: in `decomp/` |
| Steam's language counts as English, as in the original without Steam. If `config.ini` has another `SteamLanguage`, the game starts in English, unless that is `useconfig` | `app_start.cpp` | `f_004949a0`: in `decomp/`, needs Steam |
| Let-go mouse buttons are sent in `Manager::Update`, not just before it | `interface_input.cpp` | `0049f600`: none |
| A label flag (`0x1000000`) is copied, but its use isn't known | `Interface.h` | `006bcc60`: none |
| Shader values at `0x54` and `0x144`, and the four picture modes, are copied, but their meaning isn't known | `Drawing.h` | The drawing functions are in `decomp/`; the answer is in the shaders |
| A GUID and a number in saved games are copied, but their use isn't known | `save_header.h` | `007988d0`, `007965e0`: none |
| The `Advisors` exception is left out | `interface_input.cpp`, `interface_frame.cpp` | `f_0067dd60`: in `decomp/`, but the setting it reads has no sure name |
| Nothing looks for a 3D screen (NVIDIA's), so `App::stereo` is always off. The mouse's picture for it is tested only for its values, not on such a screen | `app.cpp` | `00821827`, `0081c400`: none |
| Browsers don't tell scan codes, other resolutions or the refresh rate: 0, one, and 60 Hz | `platform/web/` | Can't be decompiled |
| On the web, dates and times of saves are empty, and the mouse can't be kept inside | `platform/web/` | Nothing to decompile; the browser can do both |

Changed on purpose (Sticky Keys, `FrontEndPopup`, controls that go away, missing buttons and others): see "Known differences" in `overrides/README.md`.

## 2. Missing, needs decompiling

| Function | Bytes | For |
|---|---|---|
| `006bdb20` | 2,110 | The size of text |
| `006bbaf0` | 2,121 | Drawing text; `006bf2a0` calls it |
| `006bf2a0` | 3,591 | Drawing text |
| `0066dc20` | 1,775 | `PlayerSummary`; only counted now |
| `00760680` | 1,742 | The Hall of Fame's list (`UI.GetHallofFameData`) |
| `006ac0e0` | 854 | The layout of a `Meter`'s ring; its value is kept, but the ring isn't drawn |
| `007b58f0` | 1,534 | Switching on the packages and mods that a save needs; such a save is refused now |
| `007b5ef0` | 1,417 | The same for a replay (`ActivateModsAndDLCForReplay`) |
| `007d79a0` | 1,724 | Preparing the network for a game; left out, as a single player game needs none |

Scripts of a running game that stop because they ask for the map's drawing. Each stops at one line, and what follows it isn't set up:

| Script | Asks for |
|---|---|
| `MiniMapPanel.lua:6` | `GetStrategicViewOverlays` |
| `PlotHelpManager.lua:349` | `Events.CameraViewChanged` |
| `TerrainPanel.lua:24` | `Water_SetAutoReload` |
| `DebugMode.lua:197` | `ArtInfo` |
| `DebugMenu.lua:254` | `Events.ParticleEffectStatsResponse` |

Only counted in a running game: messages on the map (`AddCityMessage`, `AddPlotMessage`, `AddPopupText`), camera moves (`LookAt`, `centerCamera`, `DirectionAction`),
the strategic view, borders, fights, and where units and cities are on the map, so unit flags and city banners don't appear.

Not known yet: the screen that `f_00682d80` draws first while a game runs (`+0x9804` in the interface's manager), and what sets it. The port doesn't draw it.

## 3. Waiting for an update of `decomp/`

No source. `925acf35` adds animation curves for 3D models, which nothing here uses yet. It also lists `00468310`, `0049f600`, `00672a20`, `00672ae0`, `006a8190` and `006a92f0`,
so these functions of section 6 can now be decompiled there.

## 4. Already in `decomp/`, not ported

| Function | For | Waits for |
|---|---|---|
| `f_006ba040`, `f_006bb640`, `f_006ba3f0`, `f_006c00c0`, `f_006c0540`, `f_006c0a70`, `f_006c0e10`, `f_006c1280`, `f_006c17b0`, `f_006bd200` | Text | Section 2 |
| `f_00682ba0` | Placing the mouse's 3D picture on the map. Until then it is made but not drawn, and `f_00688560`'s message handler is left out | The map |
| `f_006c5c90` | World anchors on a hex | The map's view and heights (`005105a0`, no source, and `f_0050d490`) |
| `f_00494fd0`, `f_004b84f0` | Keeping the last game's settings. Reading them is ported | Leave to write the player's files |
| `f_006cc660` | A civilization's own unit pictures | The pictures' file (`f_004fd350`) |
| `f_0068cb20`, `f_006ac440`, `f_006aca10`, `f_006accb0` | The ring of a `Meter` | `006ac0e0` |
| `UI`'s `DeleteSavedGame`, `DeleteReplayFile` | The save, load and replay menus | Leave to remove the player's files |
| `UI`'s leaderboards, and saves in Steam's cloud | The Hall of Fame, the save and load menus | Steam |
| `UI`'s `HighlightCanPlacePlots`, `CenterCamera`, `AddPopupText` | The map | The map |
| Sound: about 600 functions from `0086c700` to `00880a00` and `00783000` to `00793000`, such as `f_00877160`, `f_00878510`, `f_00872f10`. `UI`'s `PauseSounds` and `IsSoundPaused` go with it | Music, speech and effects | Nothing to start: reading the XML and choosing sounds. Playing them needs a replacement for `mss32.dll`, which is 32-bit. 14 of them have no source, such as `00792e90` (1,405), `00871780` (967) and `0087ad80` (765) |
| The strategic view, from `f_005d5d30` to `f_005de610` | The flat map, and `MiniMapPanel.lua` | Its drawing: 13 functions there have no source, the largest `005de610` (2,398), `005d9870` (1,738), `005dd000` (1,641) and `005d88c0` (1,636) |
| `UI`'s `UnlockAchievement` | Achievements | Steam |
| `UI`'s `DebugKeyHandler` | The debug panel's keys | The debug panel |
| `UI`'s `SetNextGameState` (`f_00667150`) | No script of the game uses it | The meaning of some of its calls |
| `Locale.IsUTF8` (`f_007638a0`) | No script of the game uses it | Left out: in the original it never ends for most texts |
| `SetForceIME`, `SetForceNonIME` (`f_006b9a20`) | East Asian typing | East Asian typing |
| `SetTextureHandle` (`f_006a9cb0`) | The small map | The map |
| `f_00667cf0`, `f_00667e40` | Offers to another person | The network |

## 5. Already in `decomp/`, but the port was read from the original

Nothing.

## 6. Ported from the machine code, no source to check against

Not guesses either, but only the original's code can confirm them. Source can also sit in another function's file, so check with the matcher: `python tools/c5d.py match --addr 0x<address>` in civ5-decomp. Sizes in bytes; those without one aren't in the decomp's list of functions, so they have to be added there first.

| File | Functions |
|---|---|
| `Interface.h` | `006bcc60` (336). A draft does the same, but isn't an exact match, so it isn't in civ5-decomp |
| `app.cpp` | `0049f600` |
| `engine_catalog.cpp` | `00462e20` (231), `00462f10` (171), `00464400` (194), `004644d0` (80), `0046e1b0` (194), `0046e490` (420), `0046ec90` (700), `0046f100` (266), `0046f3c0` (422), `0047fbb0` (105), `0047fc20` (861), `0047ff80` (496), `00480170` (428), `00480680` (173), `00480730` (177), `004807f0` (176), `00480940` (112), `004828d0` (198), `004829a0` (832), `00491a20` (127), `00491aa0` (92), `00461a30` (114), `00480320` (390) |
| `engine_config.cpp` | `0046c060` (236), `0046c150` (716), `00483fc0` (340), `00484120` (360), `00483960` (205) |
| `engine_files.cpp` | `0045a220` (100), `00461f80` (292), `0046c8b0` (110), `0046c950` (107), `0046c9c0` (40), `0046cf80` (613), `0046d990` (385), `0046db20` (213), `00486a00` (112), `00486a90` (344), `00486bf0` (344), `00490630` (62), `00486920`, `00461c10` (433), `00461dd0` (430), `00462190` (205) |
| `engine_interface.cpp` | `00672600`, `00672ae0`, `0066ce00` (407), `006703c0`, `006726a0` (418), `00672850` (463), `00674210` (1,305) |
| `engine_logs.cpp` | `00468500` (437), `004686c0` (411), `00484670` (114), `00468310`, `00468340` |
| `engine_script_system.cpp` | `006c76a0` |
| `engine_settings.cpp` | `00466480` (279), `004776e0` (125) |
| `fireworks.cpp` | `0045f8e0` (952) |
| `game_saver.cpp` | `004626c0` (602), `00799e60` (632) |
| `game_starter.cpp` | `004adde0` (2,007) |
| `game_view.cpp` | `004d2f80` (1,718) |
| `game_view.h` | `004d2a60` (96), `004d2100` (859, partly) |
| `interface.cpp` | `00681580` (1,247) |
| `interface_control_drawing.cpp` | `006b2d40` (894), `006b30c0` (894), `006a8190` |
| `interface_controls.cpp` | `00674f90` (85), `0068c2b0` (97), `0069f5a0` (250), `006a8f90` (476), `006aaf10` (916), `006b4380` (944), `006b6fd0` (990), `006b75c0` (619), `006c5730` (1,250), `006a92f0`, `0069a930` (246), `0069b350` (444) |
| `interface_drawing.cpp` | `00689010` (586) |
| `interface_events.cpp` | `0042f810` |
| `interface_input.cpp` | `0067f980` (481), `00683860` (454), `00683bc0` (329), `00686ab0` (1,747), `00695240` (1,001), `006b6270` (495) |
| `interface_state.h` | `00672a20` |
| `interface_tips.cpp` | `0067c630` (113) |
| `lua_host.cpp` | `006c7940` (311) |
| `lua_options.cpp` | `004b50d0` (4,269) |
| `lua_map.cpp` | `00675f40` |
| `lua_ui_game.cpp` | `0075e680`, `0075e880` |
| `mod_actions.cpp` | `00408d50` (401) |
| `mod_queries.cpp` | `0040abc0` (1,510), `0040b1b0` (1,971), `0040b9e0` (1,175), `0040be80` (1,618) |
| `mods.cpp` | `0040f110` (169), `004105e0` (5,482) |
| `packages.cpp` | `006211d0` (84), `006216e0` (357) |
| `renderer.cpp` | `0082e330` (1,046) |
| `rules_database.cpp` | `00625240` (115) |
| `save_header.cpp` | `007965e0` (2,350) |
| `save_header.h` | `007988d0` (2,561) |
| `db/lua_tables.cpp` | `1000b1e0`, `1000b200`, `1000b2e0`, `1000b390`, `1000b6f0`, `1000b870`, `1000bcb0`, `1000bdd0` |
| `db/f_10003470.cpp` | `10003470` |
| `loc/f_100012c0.cpp` | `100012c0` |

`0040b1b0` and `004829a0` have a file in `decomp/`, but it is unfinished. `0046d990` has source in `f_0046ccc0.cpp` that isn't an exact match.

Another 203 engine functions have no file of their own, but an exact match inside another function's file (checked with the matcher on 2027-01-01, at `5935bdb5`). 47 of them are compared with the port; for the other 156 that isn't recorded.

The gameplay DLL's libraries (`fireworks`, `flua`, `util`, `world_builder_map`) come from the original DLL and the SDK's libraries. civ5-decomp doesn't cover them.

## 7. Not compared with the original

- `00681580` (its end) and `00674f90`
- The picture on screen. The web's was compared with x64's by hand in eight screens of the menus, not in a game
- A new game and its turns with the same seeds
- The screens of a running game, and `UI` and `Network` there
- The port's saves, replays and maps, opened in the original
- Starting from a map file, with random settings or as a scenario; saves with mods
- The choice of graphics options for a real card, next to the original. Its tests use made-up cards
- Script functions listed under "Known differences" in `overrides/README.md`
