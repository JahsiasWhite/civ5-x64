// The engine's Lua: one main state, and a thread with its own globals for each script.
#pragma once
#include "Database/Connection.h"

struct lua_State;

namespace Engine {

// The engine has one, and so must a program: the Lua functions reach it through globals.
// Scripts come from the engine's list of files.
class LuaHost {
public:
    // log gets errors and what scripts print.
    LuaHost(Database::Connection& gameDatabase, void (*log)(const char* text));
    ~LuaHost();

    lua_State* CreateThread(const char* name);
    void DestroyThread(lua_State* thread);
    bool RunFile(lua_State* thread, const char* path);
    // Calls the function under its arguments; an error is logged.
    bool Call(lua_State* thread, int arguments, int results);

private:
    lua_State* m_state;
};

}
