// The engine's view of a running game, without the graphics: it is what moves the game on.
#pragma once

// 004d2a60: the last steps of loading. The game runs once its start message has come back.
void EnterGameView();
// 004c9240: before another game is loaded
void LeaveGameView();
bool IsInGameView();
// One frame, with the seconds since the last one.
void UpdateGameView(float seconds);
