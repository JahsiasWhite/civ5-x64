Code only the native Windows build uses.

| File | What it does |
|---|---|
| `window.cpp` | The window and the loop that runs the game: `f_0046a1c0`, `0046a4d0`, `f_0046a480`, `f_00469f70`, `f_00492d20`, `f_00494d50`, and the part of `00681580` for a window in a frame, which was read from the original. Also what the screen can show: `00824240`, `004b38f0`, `004b3930`, `004b39d0`, read from the original, for one screen |
| `main.cpp` | Starts the game with the player's window size (`f_00492960`). The settings are only read |

To watch for:
- Until something is drawn, `DwmFlush` keeps the loop at the screen's pace.
- The original adds a keyboard hook each time the window comes to the front and only takes the last one away. The port keeps one.
