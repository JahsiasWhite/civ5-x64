// Sets up and runs a game with only AI players.
#pragma once
#include "CvGameCoreDLLPCH.h"
#include <string>

struct HeadlessGameSettings {
    std::string map = "Pangaea";  // map script, without .lua
    std::string world = "WORLDSIZE_DUEL";
    int players = 0;              // 0: the world size's own number
    int cityStates = -1;          // -1: the world size's own number
    unsigned int seed = 1;
};

// The rules must be loaded. Returns false if the game can't be set up.
bool StartHeadlessGame(const HeadlessGameSettings& settings);

enum HeadlessTurn { TURN_PLAYED, TURN_GAME_WON, TURN_STUCK };

// Plays until the turn number changes or somebody wins.
HeadlessTurn PlayHeadlessTurn();
