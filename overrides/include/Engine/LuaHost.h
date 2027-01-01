// The engine's Lua: one main state, and a thread with its own globals for each script.
#pragma once
#include "Events.h"
#include <functional>
#include <string>
#include <vector>
namespace Database { class Connection; }

struct lua_State;

namespace Engine {

class Mods;

// The engine has one, and so must a program: the Lua functions reach it through globals.
// Scripts come from the engine's list of files.
class LuaHost {
public:
    // log gets errors and what scripts print.
    LuaHost(Database::Connection& gameDatabase, void (*log)(const char* text));
    ~LuaHost();

    // The gameplay DLL's own functions, for threads made after this.
    void SetGameCore(int (*registerGameData)(lua_State*));

    // Libraries of the interface's threads that need more than the engine, for threads made after this
    void SetScreenLibraries(void (*give)(lua_State* L, lua_State* thread));

    // Modding, for threads made after this
    void SetMods(Mods* mods);
    // Drops what GameInfo and GameDefines have read, before the rules change.
    void ForgetDatabase();
    // Looks again for the files that include() finds.
    void RefreshIncludes();

    lua_State* CreateThread(const char* name);
    // For a screen of the interface
    lua_State* CreateInterfaceThread(const char* name);
    // The interface's scripts also get GameEvents, where they add functions for the DLL to call.
    void GiveGameEvents(lua_State* thread);
    void DestroyThread(lua_State* thread);
    bool RunFile(lua_State* thread, const char* path);
    // Calls the function under its arguments; an error is logged.
    bool Call(lua_State* thread, int arguments, int results);

    lua_State* GetState() const { return m_state; }

private:
    lua_State* m_state;
};

// What the interface's scripts ask about the program, and ask of it
struct ScreenMode {
    int width, height, refresh, scaling, output, adapter;
};
// The defaults of f_004b41e0 depend on it.
struct GraphicsCard {
    int level = 6, flags = 0;   // from the engine's list of cards at 00a26188; 6 if it isn't there
    int directX = 0;            // 02cdad9c: 7 for 10.0, 9 for 10.1, 10 for 11.0
    unsigned int samples = 0;   // 02cd2d88: a bit for each number of samples it can draw with
};
struct ScreenState {
    bool legalShown = false; // the first screen was shown
    bool exit = false;       // the game should end
    int height = 768;        // the window's, inside its frame
    int desktopWidth = 1024, desktopHeight = 768;
    std::vector<ScreenMode> modes; // what the screen can show
    GraphicsCard card;
    std::string spokenLanguage = "en_US";
    int gameState = 3;       // CIV5_GS_…: 2 while a game loads, 3 in the menus, 9 in a game
    int heldKeys = 0;        // 1 control, 2 alt, 4 shift
    void (*sendEvent)(const char* name, const std::vector<EventValue>& values) = nullptr; // to the scripts, at the end of the frame
    void (*queuePopup)(const char* path, unsigned int priority) = nullptr; // a part of a screen
    bool debugPanel = false; // screens are read again when their files change
    bool debugLibrary = false; // the interface's scripts get Lua's debug library
    // The program's window, if it has one
    std::function<void(bool on)> bindMouse; // keeps the mouse inside
    std::function<void(int key)> postKey;   // as if the player pressed it
};
ScreenState& GetScreenState();

}
