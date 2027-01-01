Code only the native Windows build uses.

| File | What it does |
|---|---|
| `window.cpp` | The window and the loop that runs the game: `f_0046a1c0`, `0046a4d0`, `f_0046a480`, `f_00469f70`, `f_00492d20`, `f_00494d50`, `f_00686250`, and the part of `00681580` for a window in a frame, which was read from the original. Also what the screen can show: `00824240`, `004b38f0`, `004b3930`, `004b39d0`, read from the original, for one screen |
| `renderer.cpp` | Draws the interface with DirectX 11: the device (`f_008215c0`), the window's surface (`f_00827f70`, `0082e330`), states (`f_008244d0`, `f_008282d0`, `f_008247c0`), vertices (`f_008218d0`, `f_0067d270`, `f_006a5300`), textures (`f_00821e20`) and drawing (`f_008268d0`, `f_00825670`, `f_008255d0`). `0082e330` and `0067d1f0` (the colour behind everything) were read from the original |
| `main.cpp` | Starts the game with the player's window size, MSAA and vertical sync (`f_00492960`, `f_00493630`), if it isn't running yet (`f_004a1050`). The settings are only read |

To watch for:
- The shaders are the game's own. They are read from the player's `CivilizationV_DX11.exe` at the addresses in `f_007e6640`, and never copied here. Another version of that file is refused.
- Left out: the graphics makers' own libraries, lists of commands made on other threads, the whole screen, FP16 colours for leaders, and what only the 3D map uses.
- The picture wasn't compared with the running game's.
- The original adds a keyboard hook each time the window comes to the front and only takes the last one away. The port keeps one.
