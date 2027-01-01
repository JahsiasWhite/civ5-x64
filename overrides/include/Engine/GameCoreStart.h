// How a program with the interface starts the gameplay DLL, which the engine's library doesn't know.
#pragma once
#include <string>
namespace Database { class Connection; }

namespace Engine {

class LuaHost;

struct GameCoreParts {
    Database::Connection* rules;
    Database::Connection* mods;
    LuaHost* lua;
    std::string folder;   // for saved games and the like
    std::string settings; // the player's settings files, which are only read
};
struct LanguageChoice {
    std::string text, spoken;
    bool noFallback; // texts that the language doesn't have aren't shown in English
};
// Folders are UTF-8 and end with a slash.
struct GameCoreStart {
    LanguageChoice (*readLanguages)(const std::string& settings); // can be called before the start
    bool (*start)(const GameCoreParts& parts);
    void (*stop)(); // after the last script

    // A single player game, for App
    void (*startGame)();    // with the setup's choices; the game is made by the next runMessages
    bool (*runMessages)();  // true if a game was made
    void (*enterGame)();    // after the game's screens are read
    bool (*finishLoading)(); // false until the player's start message has come back
    void (*selectFirst)();  // selects a unit and looks at it
    void (*updateGame)(float seconds);
    void (*leaveGame)();
    bool (*isGridOn)();     // the player's option
    void (*popupProcessed)(int type); // the player closed it

    bool (*canLoad)(const std::string& path); // false if it isn't a save, or other packages and mods have to be on
    bool (*loadGame)(const std::string& path); // in place of the running game; true if a game was made
};

}

extern const Engine::GameCoreStart g_gameCoreStart;
