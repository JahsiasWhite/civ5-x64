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
// Folders are UTF-8 and end with a slash.
struct GameCoreStart {
    bool (*start)(const GameCoreParts& parts);
    void (*stop)(); // after the last script
};

}

extern const Engine::GameCoreStart g_gameCoreStart;
