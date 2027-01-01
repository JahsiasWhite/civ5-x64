// The engine's Lua: one main state, and a thread with its own globals for each script.
#pragma once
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

    // Modding, for threads made after this
    void SetMods(Mods* mods);
    // Drops what GameInfo and GameDefines have read, before the rules change.
    void ForgetDatabase();
    // Looks again for the files that include() finds.
    void RefreshIncludes();

    lua_State* CreateThread(const char* name);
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

}
