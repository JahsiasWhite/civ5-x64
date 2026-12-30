// Starting a new single player game, as the engine does (CvInitMgr).
#pragma once

// 007d6210: the player whose machine this is takes their slot. Only the setup's part; the network isn't ported.
void ConnectLocalPlayer(int player, const char* nickname);
// 007c57f0: starts the game with the settings in the pregame. ICvGame1::IsFinalInitialized tells if it worked.
void StartNewGame();
// The same end for a game that was loaded.
void BeginLoadedGame();
