# Gaps

Made on 2027-01-01 from the addresses and comments in `overrides/` and `platform/`. Code that cites no address could be missing here.
`decomp/` is at `48014236`, the newest then. Update this file with every change that fills or finds a gap.

## 1. Stand-ins and things whose meaning isn't known

| What | Where | Source in civ5-decomp |
|---|---|---|
| The graphics options are those of an unknown graphics card, and only "no MSAA" counts as supported. x64 has a graphics card now, so these answers are out of date | `lua_options.cpp` | `004b50d0`, `004b41e0`: none. `f_004b3ec0`: in `decomp/` |
| The tablet interface is always off, all other packages are on. In the game Steam decides | `app.cpp` | Needs Steam |
| The rules come from a saved database; the original makes them again | `app.cpp` | `f_0049e690`, `f_00492b60`: in `decomp/` |
| The menus start in English | `app.cpp` | Not looked up |
| Let-go mouse buttons are sent in `Manager::Update`, not just before it | `interface_input.cpp` | `0049f600`: none |
| Two label flags are copied, but their use isn't known | `Interface.h` | `006bcc60`: none |
| Shader values at `0x54` and `0x144`, and the four picture modes, are copied, but their meaning isn't known | `Drawing.h` | The drawing functions are in `decomp/`; the answer is in the shaders |
| A GUID and a number in saved games are copied, but their use isn't known | `save_header.h` | `007988d0`, `007965e0`: none |
| The `Advisors` exception is left out | `interface_input.cpp`, `interface_frame.cpp` | `f_0067dd60`: in `decomp/`, but the setting it reads has no sure name |
| Browsers don't tell scan codes, other resolutions or the refresh rate: 0, one, and 60 Hz | `platform/web/` | Can't be decompiled |

Changed on purpose (Sticky Keys, `FrontEndPopup`, controls that go away, missing buttons and others): see "Known differences" in `overrides/README.md`.

## 2. Missing, needs decompiling

| Function | Bytes | For |
|---|---|---|
| `006bdb20` | 2,110 | The size of text |
| `006bbaf0` | 2,121 | Drawing text; `006bf2a0` calls it |
| `006bf2a0` | 3,591 | Drawing text |
| `006c0540` | 1,315 | Drawing text, one of six ways |
| `00560860`, `00889ed0`, `0045e060`, `00644cc0` | 136, 145, 32, 431 | Small functions that the text code calls |
| `0066dc20` | 1,775 | `PlayerSummary`; only counted now |

Not known yet: the screen that `f_00682d80` draws first while a game runs (`+0x9804` in the interface's manager), and what sets it. The port doesn't draw it.

## 3. Waiting for an update of `decomp/`

Nothing.

## 4. Already in `decomp/`, not ported

`f_006ba040`, `f_006bb640`, `f_006ba3f0`, `f_006c00c0`, `f_006c0a70`, `f_006c0e10`, `f_006c1280`, `f_006c17b0`, `f_006bd200` (text; they need section 2), `f_00682ba0` (the mouse's 3D picture; it needs the map), `f_006c5c90` (world anchors on a hex), `f_0068e860` (scripts told of an animation's end), `f_00686250` (the mouse's pictures), `f_004a1050` (running only once), `f_004b94f0` (advanced settings that are kept).

## 5. Already in `decomp/`, but the port was read from the original

Not guesses. Compare them with the decomp's files, then correct `overrides/README.md`.

`0040f2b0`, `004958b0`, `0049c5c0`, `0049ca00`, `0049d900`, `004d6730`, `00674bf0`, `00674dc0`, `00675a80`, `00675d10`, `006773a0`, `006774f0`, `006786e0`, `00679870`, `00679e80`, `0067a690`, `0067cd80`, `0067d840`, `00692a70`, `0069ff40`, `006afd30`, `006be5d0`, `006c3960`, `006dcca0`, `00764240`, `0076df00`, `00771830`, `007787f0`, `00779900`, `00779e00`, `00790db0`, `007aedc0`

## 6. Ported from the machine code, no source to check against

Not guesses either, but only the original's code can confirm them. Sizes in bytes; those without one aren't in the decomp's list of functions, so they have to be added there first.

| File | Functions |
|---|---|
| `Interface.h` | `006bcc60` (336) |
| `app.cpp` | `0049f600` |
| `app_start.cpp` | `00476ca0` (696) |
| `engine_catalog.cpp` | `00462e20` (231), `00462f10` (171), `00464400` (194), `004644d0` (80), `0046e1b0` (194), `0046e490` (420), `0046ec90` (700), `0046f100` (266), `0046f3c0` (422), `0047fbb0` (105), `0047fc20` (861), `0047ff80` (496), `00480170` (428), `00480680` (173), `00480730` (177), `004807f0` (176), `00480940` (112), `004825d0` (288), `004828d0` (198), `004829a0` (832), `00482e30` (218), `00491a20` (127), `00491aa0` (92), `00494360` (429) |
| `engine_config.cpp` | `0046b580` (179), `0046c060` (236), `0046c150` (716), `004831e0` (456), `00483fc0` (340), `00484120` (360) |
| `engine_files.cpp` | `0045a220` (100), `00461f80` (292), `0046c8b0` (110), `0046c950` (107), `0046c9c0` (40), `0046cf80` (613), `0046d990` (385), `0046db20` (213), `00486a00` (112), `00486a90` (344), `00486bf0` (344), `0048ff40` (801), `00490630` (62), `00486920` |
| `engine_heap.cpp` | `004769c0` (6) |
| `engine_interface.cpp` | `0066a5f0` (533), `0066ce00` (407), `00671d90` (479), `006726a0` (418), `00672850` (463), `00674210` (1,305) |
| `engine_logs.cpp` | `00468500` (437), `004686c0` (411), `00484670` (114), `00484770` (189), `00468310`, `00468340` |
| `engine_settings.cpp` | `00466480` (279), `004776e0` (125) |
| `engine_utility.cpp` | `006c7d10` (44), `006c9610` (613) |
| `f_006e41d0.cpp` | `006e3b60` (32), `006e3e80` (120) |
| `fireworks.cpp` | `0045f8e0` (952) |
| `game_core.h` | `007b2d50` (4,188) |
| `game_saver.cpp` | `004626c0` (602), `00799e60` (632) |
| `game_starter.cpp` | `004adde0` (2,007) |
| `game_view.cpp` | `004d2f80` (1,718) |
| `game_view.h` | `004d2a60` (96) |
| `interface.cpp` | `00681580` (1,247) |
| `interface_control_drawing.cpp` | `006b2d40` (894), `006b30c0` (894), `006a8190` |
| `interface_controls.cpp` | `00674f90` (85), `0068c2b0` (97), `00690740` (75), `0069a120` (117), `0069f5a0` (250), `006a5ff0` (203), `006a60c0` (2,113), `006a76d0` (1,788), `006a8f90` (476), `006aaf10` (916), `006b4380` (944), `006b6fd0` (990), `006b75c0` (619), `006c5730` (1,250), `006a92f0` |
| `interface_drawing.cpp` | `00689010` (586) |
| `interface_events.cpp` | `006ff340` (97), `00731590` (64), `00732f50` (128) |
| `interface_fonts.cpp` | `0082f580` (2,087) |
| `interface_input.cpp` | `0067f980` (481), `00683860` (454), `00683bc0` (329), `00686ab0` (1,747), `00695240` (1,001), `006a2940` (876), `006a2cb0` (1,382), `006b6270` (495) |
| `interface_tips.cpp` | `0067c630` (113) |
| `lua_host.cpp` (partly; map scripts' threads don't get it in a game) | `007781b0` (1,596) |
| `lua_database.cpp` | `006e3d00` (265), `006e3e10` (39) |
| `lua_host.cpp` | `006c7940` (311), `00778000` (429) |
| `lua_locale.cpp` | `00763580` (120), `00763600` (120), `00763680` (120), `00763700` (120) |
| `lua_options.cpp` | `004b41e0` (233), `004b50d0` (4,269) |
| `mod_actions.cpp` | `00408740` (1,455), `00408d50` (401) |
| `mod_queries.cpp` | `0040abc0` (1,510), `0040b1b0` (1,971), `0040b9e0` (1,175), `0040be80` (1,618) |
| `mod_switching.cpp` | `007b1220` (1,569) |
| `mods.cpp` | `0040f110` (169), `004105e0` (5,482) |
| `packages.cpp` | `006211d0` (84), `006223c0` (991) |
| `renderer.cpp` | `0082e330` (1,046) |
| `rules_database.cpp` | `004a7110` (2,156), `00625240` (115) |
| `save_header.cpp` | `007965e0` (2,350) |
| `save_header.h` | `007988d0` (2,561) |
| `db/lua_tables.cpp` | `1000b1e0`, `1000b200`, `1000b2e0`, `1000b390`, `1000b6f0`, `1000b870`, `1000bcb0`, `1000bdd0` |
| `db/f_10003470.cpp` | `10003470` |
| `loc/f_100012c0.cpp` | `100012c0` |

Another 161 engine functions have no file of their own, but seem to have a body inside another function's file (found by name, not checked one by one).

The gameplay DLL's libraries (`fireworks`, `flua`, `util`, `world_builder_map`) come from the original DLL and the SDK's libraries. civ5-decomp doesn't cover them.

## 7. Not compared with the original

- `00681580` (its end) and `00674f90`
- The picture on screen
- A new game and its turns with the same seeds
- The port's saves and replays, opened in the original
- Starting from a map file, with random settings or as a scenario; saves with mods
- Script functions listed under "Known differences" in `overrides/README.md`
